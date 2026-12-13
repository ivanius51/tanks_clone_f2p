#include "model/replay/Replay.h"

#include <bit>
#include <utility>

#include "model/base/BinaryStream.h"

namespace game::model
{

namespace
{
	constexpr std::uint32_t Magic{ 0x4C505254 }; // "TRPL"
	// 2 is still read; 3 added the seats' loadouts, 4 the seat totals in the checks, 5 marks the solid decor footprints.
	constexpr std::uint64_t OldestReadVersion{ 2 };
	constexpr std::uint64_t MaxEntries{ 4u * 1024u * 1024u };

	/** The records after the header, in the order they happened. */
	enum class ERecord : std::uint8_t
	{
		Frame = 1,
		DueEvents,
		Command,
		Check,
		Loadout
	};

	void WriteHeader(BinaryWriter& InWriter, const std::uint64_t InVersion, const std::uint64_t InSeed, const ReplayPreconditions& InPreconditions)
	{
		InWriter.WriteU32(Magic);
		InWriter.WriteVarUint(InVersion);
		InWriter.WriteU64(InSeed);
		InWriter.WriteString(InPreconditions.Level);
		InWriter.WriteString(InPreconditions.LevelData);
		InWriter.WriteVarUint(static_cast<std::uint32_t>(InPreconditions.LevelIndex));
		InWriter.WriteString(InPreconditions.Difficulty);
		InWriter.WriteVarUint(InPreconditions.Upgrades.Size());
		for (const auto& Upgrade : InPreconditions.Upgrades)
		{
			InWriter.WriteString(Upgrade.first);
			InWriter.WriteVarUint(static_cast<std::uint32_t>(Upgrade.second));
		}
		InWriter.WriteVarUint(static_cast<std::uint32_t>(InPreconditions.LevelDeaths));
		InWriter.WriteString(InPreconditions.Build);
	}

	void WriteCommand(BinaryWriter& InWriter, const std::string& InActor, const ECommandType InCommand)
	{
		InWriter.WriteU8(static_cast<std::uint8_t>(ERecord::Command));
		InWriter.WriteString(InActor);
		InWriter.WriteU8(static_cast<std::uint8_t>(InCommand));
	}

	void WriteNumber(BinaryWriter& InWriter, const ERecord InRecord, const std::uint64_t InValue)
	{
		InWriter.WriteU8(static_cast<std::uint8_t>(InRecord));
		InWriter.WriteVarUint(InValue);
	}

	void WriteColor(BinaryWriter& InWriter, const bool bInSet, const Color& InColor)
	{
		InWriter.WriteU8(bInSet ? 1 : 0);
		InWriter.WriteU8(InColor.R);
		InWriter.WriteU8(InColor.G);
		InWriter.WriteU8(InColor.B);
	}

	bool ReadColor(BinaryReader& InReader, Color& OutColor)
	{
		const bool bSet{ InReader.ReadU8() != 0 };
		const std::uint8_t Red{ InReader.ReadU8() };
		const std::uint8_t Green{ InReader.ReadU8() };
		const std::uint8_t Blue{ InReader.ReadU8() };
		OutColor = Color(Red, Green, Blue);
		return bSet;
	}

	void WriteLoadout(BinaryWriter& InWriter, const std::uint8_t InSeat, const SeatLoadout& InLoadout)
	{
		InWriter.WriteU8(static_cast<std::uint8_t>(ERecord::Loadout));
		InWriter.WriteU8(InSeat);
		InWriter.WriteVarUint(InLoadout.Upgrades.Size());
		for (const auto& Upgrade : InLoadout.Upgrades)
		{
			InWriter.WriteString(Upgrade.first);
			InWriter.WriteVarUint(static_cast<std::uint32_t>(Upgrade.second));
		}
		InWriter.WriteVarUint(static_cast<std::uint32_t>(InLoadout.DamageSteps));
		WriteColor(InWriter, InLoadout.Colors.bHull, InLoadout.Colors.Hull);
		WriteColor(InWriter, InLoadout.Colors.bTurret, InLoadout.Colors.Turret);
	}

	/** Gives a ScriptPlayer the step number and takes its commands; a recording holds nothing else. */
	class CommandWorld : public IScriptWorld
	{
	public:
		CommandWorld(const std::uint32_t InTick, ReplayPlayer::CommandSink& InSink)
			: Tick(InTick)
			, Sink(InSink)
		{
		}

		std::uint32_t GetTick() const override { return Tick; }
		void SendCommand(const std::string& InActor, const ECommandType InCommand) override { Sink(InActor, InCommand); }
		bool HasActor(const std::string&) const override { return true; }
		bool IsGone(const std::string&) const override { return false; }
		Vec2f GetCell(const std::string&) const override { return {}; }
		bool IsAt(const std::string&, const Vec2f&) const override { return true; }
		bool IsFacing(const std::string&, const std::string&) const override { return true; }
		bool HasEvent(const std::string&) const override { return true; }
		void MoveTo(const std::string&, const Vec2f&) override {}
		void Face(const std::string&, const std::string&) override {}
		void Shoot(const std::string&) override {}
		void ShowCaption(const std::string&) override {}
		void StopActor(const std::string&) override {}

	private:
		std::uint32_t Tick;
		ReplayPlayer::CommandSink& Sink;
	};
}

void Replay::Write(std::ostream& InStream) const
{
	BinaryWriter Writer(InStream);
	WriteHeader(Writer, Version, Seed, Preconditions);
	std::size_t Command{ 0 };
	std::size_t Check{ 0 };
	std::size_t Loadout{ 0 };
	for (; Loadout < Loadouts.Size() && Loadouts[Loadout].Tick == 0; ++Loadout)
	{
		WriteLoadout(Writer, Loadouts[Loadout].Seat, Loadouts[Loadout].Loadout);
	}
	for (std::size_t Index = 0; Index < Frames.Size(); ++Index)
	{
		const std::uint32_t Tick{ static_cast<std::uint32_t>(Index + 1) };
		WriteNumber(Writer, ERecord::Frame, Frames[Index].Microseconds);
		if (Frames[Index].DueEvents > 0)
		{
			WriteNumber(Writer, ERecord::DueEvents, Frames[Index].DueEvents);
		}
		for (; Loadout < Loadouts.Size() && Loadouts[Loadout].Tick <= Tick; ++Loadout)
		{
			WriteLoadout(Writer, Loadouts[Loadout].Seat, Loadouts[Loadout].Loadout);
		}
		for (; Command < Commands.Steps.Size() && Commands.Steps[Command].Tick <= Tick; ++Command)
		{
			WriteCommand(Writer, Commands.Steps[Command].Actor, Commands.Steps[Command].Command);
		}
		for (; Check < Checks.Size() && Checks[Check].Tick <= Tick; ++Check)
		{
			WriteNumber(Writer, ERecord::Check, Checks[Check].Hash);
		}
	}
}

bool Replay::HasMagic(const std::string& InBytes)
{
	return InBytes.size() >= 4 && InBytes.compare(0, 4, "TRPL") == 0;
}

std::optional<Replay> Replay::Read(std::istream& InStream)
{
	BinaryReader Reader(InStream);
	if (Reader.ReadU32() != Magic)
	{
		return std::nullopt;
	}
	const std::uint64_t Version{ Reader.ReadVarUint() };
	if (Version < OldestReadVersion || Version > Replay::FormatVersion)
	{
		return std::nullopt;
	}
	Replay Result;
	Result.Version = Version;
	Result.Seed = Reader.ReadU64();
	ReplayPreconditions& Before{ Result.Preconditions };
	Before.Level = Reader.ReadString();
	Before.LevelData = Reader.ReadString();
	Before.LevelIndex = static_cast<int>(static_cast<std::uint32_t>(Reader.ReadVarUint()));
	Before.Difficulty = Reader.ReadString();
	const std::uint64_t UpgradeCount{ Reader.ReadVarUint() };
	for (std::uint64_t Index = 0; Reader.IsOk() && Index < UpgradeCount && Index < MaxEntries; ++Index)
	{
		std::string Id{ Reader.ReadString() };
		const int Level{ static_cast<int>(Reader.ReadVarUint()) };
		Before.Upgrades.PushBack({ std::move(Id), Level });
	}
	Before.LevelDeaths = static_cast<int>(Reader.ReadVarUint());
	Before.Build = Reader.ReadString();
	if (!Reader.IsOk())
	{
		return std::nullopt;
	}

	while (Reader.IsOk() && Result.Frames.Size() < MaxEntries)
	{
		const ERecord Record{ static_cast<ERecord>(Reader.ReadU8()) };
		const std::uint32_t Tick{ static_cast<std::uint32_t>(Result.Frames.Size()) };
		if (Record == ERecord::Command)
		{
			ScriptStep Step;
			Step.Kind = ScriptStepKind::Command;
			Step.Tick = Tick;
			Step.Actor = Reader.ReadString();
			const std::uint8_t Command{ Reader.ReadU8() };
			if (!Reader.IsOk() || Command >= static_cast<std::uint8_t>(ECommandType::Count))
			{
				break;
			}
			Step.Command = static_cast<ECommandType>(Command);
			Result.Commands.Steps.PushBack(std::move(Step));
			continue;
		}
		if (Record == ERecord::Loadout)
		{
			ReplayLoadout Entry;
			Entry.Tick = Tick;
			Entry.Seat = Reader.ReadU8();
			const std::uint64_t Count{ Reader.ReadVarUint() };
			for (std::uint64_t Index = 0; Reader.IsOk() && Index < Count && Index < MaxEntries; ++Index)
			{
				std::string Id{ Reader.ReadString() };
				const int Level{ static_cast<int>(Reader.ReadVarUint()) };
				Entry.Loadout.Upgrades.PushBack({ std::move(Id), Level });
			}
			Entry.Loadout.DamageSteps = static_cast<int>(Reader.ReadVarUint());
			Entry.Loadout.Colors.bHull = ReadColor(Reader, Entry.Loadout.Colors.Hull);
			Entry.Loadout.Colors.bTurret = ReadColor(Reader, Entry.Loadout.Colors.Turret);
			if (!Reader.IsOk())
			{
				break;
			}
			Result.Loadouts.PushBack(std::move(Entry));
			continue;
		}
		// A check is a hash, the other records are small numbers; all are written the same way.
		const std::uint64_t Value{ Reader.ReadVarUint() };
		if (!Reader.IsOk())
		{
			break;
		}
		if (Record == ERecord::Frame)
		{
			Result.Frames.PushBack({ static_cast<std::uint32_t>(Value), 0 });
		}
		else if (Record == ERecord::DueEvents && Tick > 0)
		{
			Result.Frames[Tick - 1].DueEvents = static_cast<std::uint32_t>(Value);
		}
		else if (Record == ERecord::Check)
		{
			Result.Checks.PushBack({ Tick, Value });
		}
		else
		{
			break;
		}
	}
	return Result;
}

const ReplayCheck* Replay::FindCheck(const std::uint32_t InTick) const
{
	for (const ReplayCheck& Check : Checks)
	{
		if (Check.Tick == InTick)
		{
			return &Check;
		}
	}
	return nullptr;
}

const SeatLoadout* Replay::FindLoadout(const std::uint8_t InSeat, const std::uint32_t InTick) const
{
	const SeatLoadout* Found{ nullptr };
	for (const ReplayLoadout& Entry : Loadouts)
	{
		if (Entry.Seat == InSeat && Entry.Tick <= InTick)
		{
			Found = &Entry.Loadout;
		}
	}
	return Found;
}

void ReplayRecorder::AddLoadout(const std::uint8_t InSeat, const SeatLoadout& InLoadout)
{
	Current.Loadouts.PushBack({ GetTick(), InSeat, InLoadout });
	if (Stream)
	{
		BinaryWriter Writer(*Stream);
		WriteLoadout(Writer, InSeat, InLoadout);
		Stream->flush();
	}
}

void ReplayRecorder::Start(const std::uint64_t InSeed, ReplayPreconditions InPreconditions, std::ostream* const InStream)
{
	Current = Replay();
	Current.Seed = InSeed;
	Current.Preconditions = std::move(InPreconditions);
	Stream = InStream;
	if (Stream)
	{
		BinaryWriter Writer(*Stream);
		WriteHeader(Writer, Current.Version, Current.Seed, Current.Preconditions);
		Stream->flush();
	}
}

void ReplayRecorder::AddFrame(const std::uint32_t InMicroseconds)
{
	Current.Frames.PushBack({ InMicroseconds, 0 });
	if (Stream)
	{
		BinaryWriter Writer(*Stream);
		WriteNumber(Writer, ERecord::Frame, InMicroseconds);
		Stream->flush();
	}
}

void ReplayRecorder::SetDueEvents(const std::uint32_t InCount)
{
	if (InCount == 0 || Current.Frames.IsEmpty())
	{
		return;
	}
	Current.Frames[Current.Frames.Size() - 1].DueEvents = InCount;
	if (Stream)
	{
		BinaryWriter Writer(*Stream);
		WriteNumber(Writer, ERecord::DueEvents, InCount);
		Stream->flush();
	}
}

void ReplayRecorder::Add(const std::string& InActor, const ECommandType InCommand)
{
	ScriptStep Step;
	Step.Kind = ScriptStepKind::Command;
	Step.Tick = GetTick();
	Step.Actor = InActor;
	Step.Command = InCommand;
	Current.Commands.Steps.PushBack(std::move(Step));
	if (Stream)
	{
		BinaryWriter Writer(*Stream);
		WriteCommand(Writer, InActor, InCommand);
		Stream->flush();
	}
}

void ReplayRecorder::AddCheck(const std::uint64_t InHash)
{
	Current.Checks.PushBack({ GetTick(), InHash });
	if (Stream)
	{
		BinaryWriter Writer(*Stream);
		WriteNumber(Writer, ERecord::Check, InHash);
		Stream->flush();
	}
}

ReplayPlayer::ReplayPlayer(const Replay& InReplay, CommandSink InSink)
	: Source(InReplay)
	, Sink(std::move(InSink))
	, Player(InReplay.Commands)
{
}

void ReplayPlayer::Update(const std::uint32_t InTick)
{
	CommandWorld World(InTick, Sink);
	Player.Update(0.0f, World);
}

bool ReplayPlayer::Verify(const std::uint32_t InTick, const std::uint64_t InHash)
{
	const ReplayCheck* const Check = Source.FindCheck(InTick);
	if (!Check || Check->Hash == InHash)
	{
		return true;
	}
	FirstMismatch = FirstMismatch == 0 ? InTick : FirstMismatch;
	return false;
}

bool ReplayPlayer::IsFinished() const
{
	return !Player.IsRunning();
}

void StateHash::AddFloat(const float InValue)
{
	Add(std::bit_cast<std::uint32_t>(InValue));
}

} // namespace game::model
