#include "game/replay/ReplaySession.h"

#include "core/CrashAttachments.h"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <sstream>
#include <string_view>
#include <system_error>
#include <utility>
#include <stdlib.h>

#include "model/base/Log.h"
#include "model/base/Random.h"
#include "platform/ZlibCompressor.h"
#include "templates/TContainers.h"

namespace game
{

namespace
{
	ReplayRequest GRequest;
	bool bArgumentsRead{ false };

	std::filesystem::path ReadPathArgument(const std::wstring_view InKey)
	{
#if defined(_WIN32)
		for (int Index = 1; __wargv && Index < __argc; ++Index)
		{
			const std::wstring_view Argument{ __wargv[Index] };
			if (Argument.substr(0, InKey.size()) == InKey)
			{
				return std::filesystem::path(Argument.substr(InKey.size()));
			}
		}
#else
		(void)InKey;
#endif
		return {};
	}

	std::string MakeStamp()
	{
		return std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count());
	}

	/** Names are time stamps, so the oldest sort first. Crash replays are kept apart and never removed here. */
	void RemoveOldReplays(const std::filesystem::path& InFolder)
	{
		std::error_code Error;
		TArray<std::filesystem::path> Found;
		for (const std::filesystem::directory_entry& Entry : std::filesystem::directory_iterator(InFolder, Error))
		{
			if (Entry.path().extension() == ".replay" && Entry.path().filename().string().rfind("crash_", 0) != 0)
			{
				Found.PushBack(Entry.path());
			}
		}
		std::sort(Found.begin(), Found.end());
		for (std::size_t Index = 0; Index + ReplaySession::KeptReplays < Found.Size(); ++Index)
		{
			std::filesystem::remove(Found[Index], Error);
		}
	}
}

void ReplaySession::SetRequest(ReplayRequest InRequest)
{
	GRequest = std::move(InRequest);
}

ReplayRequest ReplaySession::TakeRequest()
{
	ReplayRequest Request{ std::move(GRequest) };
	GRequest = ReplayRequest();
	if (!bArgumentsRead && !Request.bRecord && !Request.Playback.Has())
	{
		bArgumentsRead = true;
		if (const std::filesystem::path Source = ReadPathArgument(L"--replay="); !Source.empty())
		{
			Request.Playback = Load(Source);
		}
		else
		{
			Request.RecordPath = ReadPathArgument(L"--record=");
			Request.bRecord = !Request.RecordPath.empty();
		}
	}
	return Request;
}

TUniquePtr<ReplaySession> ReplaySession::Create(ReplayRequest InRequest, model::ReplayPreconditions InPreconditions, const std::filesystem::path& InFolder)
{
	TUniquePtr<ReplaySession> Result;
	if (InRequest.Playback.Has())
	{
		Result = MakeUnique<ReplaySession>();
		Result->bPlayback = true;
		Result->Source = std::move(InRequest.Playback);
		Result->Seed = Result->Source.Get().Seed;
		if (Result->Source.Get().Preconditions.Build != InPreconditions.Build)
		{
			model::Log::Warn("replay: recorded by another build, it may drift");
		}
		return Result;
	}
	if (!InRequest.bRecord && InFolder.empty())
	{
		return Result;
	}
	Result = MakeUnique<ReplaySession>();
	Result->bRecording = true;
	Result->Seed = InRequest.Seed.Has() ? InRequest.Seed.Get() : model::MakeTimeSeed();
	Result->SavePath = InRequest.RecordPath;
	std::ostream* Live{ nullptr };
	if (!InFolder.empty())
	{
		std::error_code Error;
		std::filesystem::create_directories(InFolder, Error);
		// A part left by a crash is renamed; one that is still being written is locked and stays.
		TArray<std::filesystem::path> Left;
		for (const std::filesystem::directory_entry& Entry : std::filesystem::directory_iterator(InFolder, Error))
		{
			if (Entry.path().extension() == ".part")
			{
				Left.PushBack(Entry.path());
			}
		}
		for (const std::filesystem::path& Old : Left)
		{
			std::filesystem::rename(Old, InFolder / ("crash_" + Old.stem().string()), Error);
		}
		const std::string Name{ MakeStamp() + ".replay" };
		Result->PartPath = InFolder / (Name + ".part");
		Result->Part.open(Result->PartPath, std::ios::binary | std::ios::trunc);
		CrashAttachments::Set("replay.part", Result->PartPath.string());
		Live = Result->Part ? &Result->Part : nullptr;
		if (Result->SavePath.empty())
		{
			Result->SavePath = InFolder / Name;
		}
	}
	Result->Recorder.Start(Result->Seed, std::move(InPreconditions), Live);
	return Result;
}

bool ReplaySession::Save(const model::Replay& InReplay, const std::filesystem::path& InPath)
{
	std::ostringstream Bytes(std::ios::binary);
	InReplay.Write(Bytes);
	const std::optional<std::string> Packed{ platform::ZlibCompressor().Compress(Bytes.str()) };
	if (!Packed)
	{
		return false;
	}
	std::ofstream File(InPath, std::ios::binary);
	File.write(Packed->data(), static_cast<std::streamsize>(Packed->size()));
	return File.good();
}

TOptional<model::Replay> ReplaySession::Load(const std::filesystem::path& InPath)
{
	TOptional<model::Replay> Result;
	std::ifstream File(InPath, std::ios::binary);
	std::string Bytes{ std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>() };
	if (!model::Replay::HasMagic(Bytes))
	{
		Bytes = platform::ZlibCompressor().Decompress(Bytes).value_or(std::string());
	}
	std::istringstream Stream(Bytes, std::ios::binary);
	if (std::optional<model::Replay> Read = model::Replay::Read(Stream))
	{
		Result.Set(std::move(*Read));
	}
	else
	{
		model::Log::Error("replay: cannot read %s", InPath.string().c_str());
	}
	return Result;
}

void ReplaySession::RecordFrame(const std::uint32_t InMicroseconds)
{
	++Tick;
	if (bRecording)
	{
		Recorder.AddFrame(InMicroseconds);
	}
}

void ReplaySession::RecordDueEvents(const std::uint32_t InCount)
{
	if (bRecording)
	{
		Recorder.SetDueEvents(InCount);
	}
}

void ReplaySession::Record(const model::ECommandType InCommand)
{
	if (bRecording)
	{
		Recorder.Add(PlayerActor, InCommand);
	}
}

void ReplaySession::RecordSlot(const std::size_t InSlot, const bool bInTaken)
{
	if (bRecording)
	{
		Recorder.Add((bInTaken ? "join" : "leave") + std::to_string(InSlot + 1), model::ECommandType::Undefined);
	}
}

void ReplaySession::RecordSlotCommand(const std::size_t InSlot, const model::ECommandType InCommand)
{
	if (bRecording)
	{
		Recorder.Add(PlayerActor + std::to_string(InSlot + 1), InCommand);
	}
}

void ReplaySession::RecordLoadout(const std::size_t InSlot, const model::SeatLoadout& InLoadout)
{
	if (bRecording)
	{
		Recorder.AddLoadout(static_cast<std::uint8_t>(InSlot), InLoadout);
	}
}

model::SeatLoadout ReplaySession::GetLoadout(const std::size_t InSlot) const
{
	const model::SeatLoadout* const Found = bPlayback ? Source.Get().FindLoadout(static_cast<std::uint8_t>(InSlot), Tick) : nullptr;
	return Found ? *Found : model::SeatLoadout();
}

ReplaySession::EActor ReplaySession::ReadActor(const std::string& InActor, std::size_t& OutSlot)
{
	const std::pair<std::string, EActor> Kinds[] = { { PlayerActor, EActor::Command }, { "join", EActor::Join }, { "leave", EActor::Leave } };
	for (const auto& Kind : Kinds)
	{
		if (InActor.size() == Kind.first.size() + 1 && InActor.compare(0, Kind.first.size(), Kind.first) == 0 && InActor.back() >= '2' && InActor.back() <= '4')
		{
			OutSlot = static_cast<std::size_t>(InActor.back() - '1');
			return Kind.second;
		}
	}
	return EActor::Main;
}

void ReplaySession::BeginPlayback(model::ReplayPlayer::CommandSink InSink)
{
	if (bPlayback)
	{
		Playback = MakeUnique<model::ReplayPlayer>(Source.Get(), std::move(InSink));
	}
}

const model::ReplayFrame* ReplaySession::PeekFrame() const
{
	return bPlayback && Tick < Source.Get().Frames.Size() ? &Source.Get().Frames[Tick] : nullptr;
}

void ReplaySession::NextFrame()
{
	++Tick;
}

void ReplaySession::SendCommands()
{
	if (Playback)
	{
		Playback->Update(Tick);
	}
}

void ReplaySession::Check(const std::uint64_t InHash)
{
	if (bRecording)
	{
		Recorder.AddCheck(InHash);
	}
	else if (Playback && !Playback->Verify(Tick, InHash) && Playback->GetFirstMismatch() == Tick)
	{
		model::Log::Warn("replay: the state differs from the recording at frame %u", Tick);
	}
}

void ReplaySession::Finish()
{
	if (!bRecording)
	{
		return;
	}
	bRecording = false;
	Recorder.Close();
	Part.close();
	if (!SavePath.empty())
	{
		if (!Save(Recorder.GetReplay(), SavePath))
		{
			model::Log::Error("replay: cannot write %s", SavePath.string().c_str());
			return; // the part file stays
		}
		SavedPath = SavePath;
	}
	if (!PartPath.empty())
	{
		CrashAttachments::Set("replay.part", {});
		std::error_code Error;
		std::filesystem::remove(PartPath, Error);
		RemoveOldReplays(PartPath.parent_path());
	}
}

} // namespace game
