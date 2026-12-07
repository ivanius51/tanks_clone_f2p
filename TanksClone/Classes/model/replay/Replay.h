#pragma once

#include <cstdint>
#include <istream>
#include <optional>
#include <ostream>
#include <string>

#include "model/base/ScriptPlayer.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game::model
{
/** The state of the simulation at one step, to find where a playback stops matching the recording. */
struct ReplayCheck
{
	std::uint32_t Tick = 0;
	std::uint64_t Hash = 0;
};

/**
 * A recorded level: what it started from and every command that mattered, as script steps (so the ScriptPlayer
 * plays it and it can be saved as a level script's JSON). Enemies are not recorded: the same seed makes them again.
 */
struct Replay
{
	std::uint64_t Seed = 0;
	float StepSeconds = 1.0f / 60.0f;
	std::string Level;
	/** Anything else the run depends on (difficulty, upgrades), kept as JSON. */
	std::string Setup;
	Script Commands;
	TArray<ReplayCheck> Checks;

	void Write(std::ostream& InStream) const;
	/** Nothing for damaged data or another format version. */
	static std::optional<Replay> Read(std::istream& InStream);
	const ReplayCheck* FindCheck(std::uint32_t InTick) const;
};

/** Collects the commands of a run. */
class ReplayRecorder
{
public:
	static constexpr std::uint32_t CheckInterval = 60;

	void Start(std::uint64_t InSeed, float InStepSeconds, std::string InLevel, std::string InSetup);
	void Add(std::uint32_t InTick, const std::string& InActor, ECommandType InCommand);
	void AddCheck(std::uint32_t InTick, std::uint64_t InHash);
	const Replay& GetReplay() const { return Current; }

private:
	Replay Current;
};

/** Feeds a replay's commands back, one simulation step at a time. */
class ReplayPlayer
{
public:
	using CommandSink = TFunction<void(const std::string&, ECommandType)>;

	ReplayPlayer(const Replay& InReplay, CommandSink InSink);

	/** Sends every command recorded for this step. Call before the step runs. */
	void Update(std::uint32_t InTick);
	/** False when the replay has a check for this step and the state differs. */
	bool Verify(std::uint32_t InTick, std::uint64_t InHash);
	bool IsFinished() const;
	/** The first step that did not match, 0 while all did. */
	std::uint32_t GetFirstMismatch() const { return FirstMismatch; }
	const Replay& GetReplay() const { return Source; }

private:
	Replay Source;
	CommandSink Sink;
	ScriptPlayer Player;
	std::uint32_t FirstMismatch = 0;
};

/** FNV-1a over the exact bits of what is added. */
class StateHash
{
public:
	void Add(const std::uint64_t InValue)
	{
		for (int Index = 0; Index < 8; ++Index)
		{
			Value = (Value ^ ((InValue >> (Index * 8)) & 0xFF)) * 0x100000001B3ull;
		}
	}
	void AddFloat(float InValue);
	std::uint64_t Get() const { return Value; }

private:
	std::uint64_t Value = 0xCBF29CE484222325ull;
};
} // namespace game::model
