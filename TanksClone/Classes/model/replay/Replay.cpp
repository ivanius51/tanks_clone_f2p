#include "model/replay/Replay.h"

#include <bit>
#include <utility>

#include "model/base/BinaryStream.h"

namespace game::model
{

namespace
{
	constexpr std::uint32_t Magic = 0x4C505254; // "TRPL"
	constexpr std::uint64_t FormatVersion = 1;
	constexpr std::uint64_t MaxEntries = 4u * 1024u * 1024u;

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
	Writer.WriteU32(Magic);
	Writer.WriteVarUint(FormatVersion);
	Writer.WriteU64(Seed);
	Writer.WriteFloat(StepSeconds);
	Writer.WriteString(Level);
	Writer.WriteString(Setup);

	// Actor names are written once; each command then takes about three bytes.
	TArray<std::string> Actors;
	const auto IndexOf = [&Actors](const std::string& InActor)
	{
		for (std::size_t Index = 0; Index < Actors.Size(); ++Index)
		{
			if (Actors[Index] == InActor)
			{
				return Index;
			}
		}
		Actors.PushBack(InActor);
		return Actors.Size() - 1;
	};
	for (const ScriptStep& Step : Commands.Steps)
	{
		IndexOf(Step.Actor);
	}
	Writer.WriteVarUint(Actors.Size());
	for (const std::string& Actor : Actors)
	{
		Writer.WriteString(Actor);
	}

	Writer.WriteVarUint(Commands.Steps.Size());
	std::uint32_t Previous = 0;
	for (const ScriptStep& Step : Commands.Steps)
	{
		Writer.WriteVarUint(Step.Tick - Previous);
		Writer.WriteVarUint(IndexOf(Step.Actor));
		Writer.WriteU8(static_cast<std::uint8_t>(Step.Command));
		Previous = Step.Tick;
	}

	Writer.WriteVarUint(Checks.Size());
	for (const ReplayCheck& Check : Checks)
	{
		Writer.WriteVarUint(Check.Tick);
		Writer.WriteU64(Check.Hash);
	}
}

std::optional<Replay> Replay::Read(std::istream& InStream)
{
	BinaryReader Reader(InStream);
	if (Reader.ReadU32() != Magic || Reader.ReadVarUint() != FormatVersion)
	{
		return std::nullopt;
	}
	Replay Result;
	Result.Seed = Reader.ReadU64();
	Result.StepSeconds = Reader.ReadFloat();
	Result.Level = Reader.ReadString();
	Result.Setup = Reader.ReadString();

	TArray<std::string> Actors;
	const std::uint64_t ActorCount = Reader.ReadVarUint();
	for (std::uint64_t Index = 0; Reader.IsOk() && Index < ActorCount && Index < MaxEntries; ++Index)
	{
		Actors.PushBack(Reader.ReadString());
	}

	const std::uint64_t CommandCount = Reader.ReadVarUint();
	std::uint32_t Tick = 0;
	for (std::uint64_t Index = 0; Reader.IsOk() && Index < CommandCount && Index < MaxEntries; ++Index)
	{
		ScriptStep Step;
		Step.Kind = ScriptStepKind::Command;
		Tick += static_cast<std::uint32_t>(Reader.ReadVarUint());
		Step.Tick = Tick;
		const std::uint64_t Actor = Reader.ReadVarUint();
		const std::uint8_t Command = Reader.ReadU8();
		if (Actor >= Actors.Size() || Command >= static_cast<std::uint8_t>(ECommandType::Count))
		{
			return std::nullopt;
		}
		Step.Actor = Actors[static_cast<std::size_t>(Actor)];
		Step.Command = static_cast<ECommandType>(Command);
		Result.Commands.Steps.PushBack(std::move(Step));
	}

	const std::uint64_t CheckCount = Reader.ReadVarUint();
	for (std::uint64_t Index = 0; Reader.IsOk() && Index < CheckCount && Index < MaxEntries; ++Index)
	{
		ReplayCheck Check;
		Check.Tick = static_cast<std::uint32_t>(Reader.ReadVarUint());
		Check.Hash = Reader.ReadU64();
		Result.Checks.PushBack(Check);
	}
	if (!Reader.IsOk())
	{
		return std::nullopt;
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

void ReplayRecorder::Start(const std::uint64_t InSeed, const float InStepSeconds, std::string InLevel, std::string InSetup)
{
	Current = Replay();
	Current.Seed = InSeed;
	Current.StepSeconds = InStepSeconds;
	Current.Level = std::move(InLevel);
	Current.Setup = std::move(InSetup);
}

void ReplayRecorder::Add(const std::uint32_t InTick, const std::string& InActor, const ECommandType InCommand)
{
	ScriptStep Step;
	Step.Kind = ScriptStepKind::Command;
	Step.Tick = InTick;
	Step.Actor = InActor;
	Step.Command = InCommand;
	Current.Commands.Steps.PushBack(std::move(Step));
}

void ReplayRecorder::AddCheck(const std::uint32_t InTick, const std::uint64_t InHash)
{
	Current.Checks.PushBack(ReplayCheck{ InTick, InHash });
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
