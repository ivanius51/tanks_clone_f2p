#pragma once

#include <cstdint>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <utility>

#include "model/base/ScriptPlayer.h"
#include "model/player/SeatLoadout.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game::model
{
/** Everything a run depends on before its first frame: the replay's header. Playback puts it all back. */
struct ReplayPreconditions
{
	/** A name for the level, for people and file names. */
	std::string Level;
	/** The level itself as level JSON, so a later edit of the level does not break the replay. Empty: the caller has it. */
	std::string LevelData;
	int LevelIndex{ 0 };
	std::string Difficulty;
	TArray<std::pair<std::string, int>> Upgrades;
	/** Deaths on this level so far: they damage the tank at the start. */
	int LevelDeaths{ 0 };
	/** The build that recorded it; another build may play it differently. */
	std::string Build;
};

/** One frame of the game: how much time passed and how many timed events ran in it. */
struct ReplayFrame
{
	std::uint32_t Microseconds{ 0 };
	std::uint32_t DueEvents{ 0 };
};

/** The state of the simulation at one frame, to find where a playback stops matching the recording. */
struct ReplayCheck
{
	std::uint32_t Tick{ 0 };
	std::uint64_t Hash{ 0 };
};

/** What a seat's tank got, from the frame it sat down (0: before the first). */
struct ReplayLoadout
{
	std::uint32_t Tick{ 0 };
	std::uint8_t Seat{ 0 };
	SeatLoadout Loadout;
};

/**
 * A recorded level: its preconditions, every frame's length and every command that mattered, as script steps (so the
 * ScriptPlayer plays it). Enemies are not recorded: the same seed makes them again. A tick is a frame number from 1.
 */
struct Replay
{
	static constexpr std::uint64_t FormatVersion{ 4 };
	/** From this format on, the state checks cover each seat's score and kills. */
	static constexpr std::uint64_t SeatTotalsVersion{ 4 };

	/** The format the run was recorded in. */
	std::uint64_t Version{ FormatVersion };
	std::uint64_t Seed{ 0 };
	ReplayPreconditions Preconditions;
	TArray<ReplayFrame> Frames;
	Script Commands;
	TArray<ReplayCheck> Checks;
	TArray<ReplayLoadout> Loadouts;

	void Write(std::ostream& InStream) const;
	/** A stream cut short (a crash while recording) gives what was written whole. Nothing without a full header. */
	static std::optional<Replay> Read(std::istream& InStream);
	static bool HasMagic(const std::string& InBytes);
	const ReplayCheck* FindCheck(std::uint32_t InTick) const;
	/** The seat's latest loadout at the frame; null when none was recorded (an older file). */
	const SeatLoadout* FindLoadout(std::uint8_t InSeat, std::uint32_t InTick) const;
};

/** Collects a run. With a stream set, every record is also appended to it at once, so a crash loses nothing. */
class ReplayRecorder
{
public:
	static constexpr std::uint32_t CheckInterval = 60;

	void Start(std::uint64_t InSeed, ReplayPreconditions InPreconditions, std::ostream* InStream = nullptr);
	void AddFrame(std::uint32_t InMicroseconds);
	/** The timed events that ran in the frame added last. */
	void SetDueEvents(std::uint32_t InCount);
	void Add(const std::string& InActor, ECommandType InCommand);
	void AddCheck(std::uint64_t InHash);
	void AddLoadout(std::uint8_t InSeat, const SeatLoadout& InLoadout);
	std::uint32_t GetTick() const { return static_cast<std::uint32_t>(Current.Frames.Size()); }
	const Replay& GetReplay() const { return Current; }
	void Close() { Stream = nullptr; }

private:
	Replay Current;
	std::ostream* Stream{ nullptr };
};

/** Feeds a replay's commands back, one frame at a time. */
class ReplayPlayer
{
public:
	using CommandSink = TFunction<void(const std::string&, ECommandType)>;

	ReplayPlayer(const Replay& InReplay, CommandSink InSink);

	/** Sends every command recorded for this frame. */
	void Update(std::uint32_t InTick);
	/** False when the replay has a check for this frame and the state differs. */
	bool Verify(std::uint32_t InTick, std::uint64_t InHash);
	bool IsFinished() const;
	/** The first frame that did not match, 0 while all did. */
	std::uint32_t GetFirstMismatch() const { return FirstMismatch; }

private:
	Replay Source;
	CommandSink Sink;
	ScriptPlayer Player;
	std::uint32_t FirstMismatch{ 0 };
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
	std::uint64_t Value{ 0xCBF29CE484222325ull };
};
} // namespace game::model
