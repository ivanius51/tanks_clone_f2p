#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

#include "model/replay/Replay.h"
#include "templates/TTemplateHelper.h"
#include "templates/TUniquePtr.h"

namespace game
{
/** What the next level should do besides recording itself: play a recording back, or force a recording. */
struct ReplayRequest
{
	bool bRecord{ false };
	/** Where a recording is saved; empty uses the replay folder (or memory only without one). */
	std::filesystem::path RecordPath;
	TOptional<model::Replay> Playback;
	/** A recording takes this seed instead of the time (to play a given run again). */
	TOptional<std::uint64_t> Seed;
};

/**
 * One level's recording or playback. A recording is written to "<folder>/<time>.replay.part" as it goes and packed
 * into "<folder>/<time>.replay" at the end; a part left over from a crash is renamed to "crash_<time>.replay".
 */
class ReplaySession
{
public:
	static constexpr const char* PlayerActor = "player";
	static constexpr std::size_t KeptReplays = 20;

	/** Applies to the next level only; an empty request clears it. */
	static void SetRequest(ReplayRequest InRequest);
	/** The pending request, or the one from "--replay=<file>" / "--record=<file>" (read once). Clears it. */
	static ReplayRequest TakeRequest();
	/** Null when there is nothing to do: no playback, no forced recording and InFolder empty. */
	static TUniquePtr<ReplaySession> Create(ReplayRequest InRequest, model::ReplayPreconditions InPreconditions, const std::filesystem::path& InFolder);

	static bool Save(const model::Replay& InReplay, const std::filesystem::path& InPath);
	/** Reads a packed replay or a raw part file. */
	static TOptional<model::Replay> Load(const std::filesystem::path& InPath);

	bool IsPlayback() const { return bPlayback; }
	bool HashesSeatTotals() const { return (bPlayback ? Source.Get() : Recorder.GetReplay()).Version >= model::Replay::SeatTotalsVersion; }
	std::uint64_t GetSeed() const { return Seed; }
	std::uint32_t GetTick() const { return Tick; }
	std::uint32_t GetFirstMismatch() const { return Playback ? Playback->GetFirstMismatch() : 0; }
	const model::Replay& GetRecording() const { return Recorder.GetReplay(); }
	const model::ReplayPreconditions& GetPreconditions() const { return bPlayback ? Source.Get().Preconditions : Recorder.GetReplay().Preconditions; }
	/** Where the finished recording went; empty until Finish saved it. */
	const std::filesystem::path& GetSavedPath() const { return SavedPath; }

	/** Starts the next recorded frame. */
	void RecordFrame(std::uint32_t InMicroseconds);
	void RecordDueEvents(std::uint32_t InCount);
	void Record(model::ECommandType InCommand);
	/** Secondary players: their commands and when their seat was taken or given up. */
	void RecordSlot(std::size_t InSlot, bool bInTaken);
	void RecordSlotCommand(std::size_t InSlot, model::ECommandType InCommand);
	void RecordLoadout(std::size_t InSlot, const model::SeatLoadout& InLoadout);
	/** Playback: what the seat's tank got by now; empty when the recording has none. */
	model::SeatLoadout GetLoadout(std::size_t InSlot) const;

	enum class EActor
	{
		Main,
		Command,
		Join,
		Leave
	};
	/** Who a recorded command is for; OutSlot is set for the secondary players. */
	static EActor ReadActor(const std::string& InActor, std::size_t& OutSlot);

	void BeginPlayback(model::ReplayPlayer::CommandSink InSink);
	/** The frame playback runs next; null at the end. */
	const model::ReplayFrame* PeekFrame() const;
	void NextFrame();
	/** Sends the commands of the current playback frame. */
	void SendCommands();

	bool IsCheckStep() const { return Tick % model::ReplayRecorder::CheckInterval == 0; }
	/** Keeps (or compares) the state. */
	void Check(std::uint64_t InHash);
	/** Saves the recording. Safe to call twice; nothing is recorded after it. */
	void Finish();

private:
	std::uint64_t Seed{ 0 };
	std::uint32_t Tick{ 0 };
	bool bRecording{ false };
	bool bPlayback{ false };
	std::filesystem::path SavePath;
	std::filesystem::path PartPath;
	std::filesystem::path SavedPath;
	std::ofstream Part;
	model::ReplayRecorder Recorder;
	TOptional<model::Replay> Source;
	TUniquePtr<model::ReplayPlayer> Playback;
};
} // namespace game
