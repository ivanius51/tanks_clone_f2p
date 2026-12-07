#include "game/replay/ReplaySession.h"

#include <fstream>
#include <iterator>
#include <sstream>
#include <string_view>
#include <utility>
#include <stdlib.h>

#include "model/base/FixedStep.h"
#include "model/base/Log.h"
#include "model/base/Random.h"
#include "platform/ZlibCompressor.h"

namespace game
{

namespace
{
	ReplayRequest GRequest;

	std::filesystem::path ReadPathArgument(const std::wstring_view InKey)
	{
#if defined(_WIN32)
		for (int Index = 1; __wargv && Index < __argc; ++Index)
		{
			const std::wstring_view Argument = __wargv[Index];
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
}

void ReplaySession::SetRequest(ReplayRequest InRequest)
{
	GRequest = std::move(InRequest);
}

TUniquePtr<ReplaySession> ReplaySession::Create(const std::string& InLevel, const std::string& InSetup)
{
	ReplayRequest Request = GRequest;
	if (!Request.bRecord && !Request.Playback.Has())
	{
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

	TUniquePtr<ReplaySession> Result;
	if (Request.Playback.Has())
	{
		const model::Replay& Source = Request.Playback.Get();
		if (Source.Level != InLevel)
		{
			model::Log::Warn("replay: recorded on level %s, not %s", Source.Level.c_str(), InLevel.c_str());
			return Result;
		}
		if (Source.Setup != InSetup)
		{
			model::Log::Warn("replay: difficulty or upgrades differ from the recording, it will drift");
		}
		Result = MakeUnique<ReplaySession>();
		Result->Source = Source;
		Result->Seed = Source.Seed;
		Result->StepSeconds = Source.StepSeconds;
	}
	else if (Request.bRecord)
	{
		Result = MakeUnique<ReplaySession>();
		Result->bRecording = true;
		Result->RecordPath = Request.RecordPath;
		Result->Seed = model::MakeTimeSeed();
		Result->StepSeconds = model::FixedStep::DefaultSeconds;
		Result->Recorder.Start(Result->Seed, Result->StepSeconds, InLevel, InSetup);
	}
	return Result;
}

bool ReplaySession::Save(const model::Replay& InReplay, const std::filesystem::path& InPath)
{
	std::ostringstream Bytes(std::ios::binary);
	InReplay.Write(Bytes);
	const std::optional<std::string> Packed = platform::ZlibCompressor().Compress(Bytes.str());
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
	const std::string Packed{ std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>() };
	const std::optional<std::string> Bytes = platform::ZlibCompressor().Decompress(Packed);
	if (Bytes)
	{
		std::istringstream Stream(*Bytes, std::ios::binary);
		if (std::optional<model::Replay> Read = model::Replay::Read(Stream))
		{
			Result.Set(std::move(*Read));
		}
	}
	if (!Result.Has())
	{
		model::Log::Error("replay: cannot read %s", InPath.string().c_str());
	}
	return Result;
}

void ReplaySession::BeginPlayback(model::ReplayPlayer::CommandSink InSink)
{
	if (Source.Has())
	{
		Playback = MakeUnique<model::ReplayPlayer>(Source.Get(), std::move(InSink));
	}
}

void ReplaySession::BeginStep()
{
	++Tick;
	if (Playback)
	{
		Playback->Update(Tick);
	}
}

void ReplaySession::Record(const model::ECommandType InCommand)
{
	if (bRecording)
	{
		Recorder.Add(Tick, PlayerActor, InCommand);
	}
}

void ReplaySession::Check(const std::uint64_t InHash)
{
	if (bRecording)
	{
		Recorder.AddCheck(Tick, InHash);
	}
	else if (Playback && !Playback->Verify(Tick, InHash) && Playback->GetFirstMismatch() == Tick)
	{
		model::Log::Warn("replay: the state differs from the recording at step %u", Tick);
	}
}

void ReplaySession::Finish()
{
	if (bRecording && !RecordPath.empty() && !Save(Recorder.GetReplay(), RecordPath))
	{
		model::Log::Error("replay: cannot write %s", RecordPath.string().c_str());
	}
}

} // namespace game
