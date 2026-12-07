#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

#include "model/replay/Replay.h"
#include "templates/TTemplateHelper.h"
#include "templates/TUniquePtr.h"

namespace game
{
/** What the next level should do: record itself, or play a recording back. */
struct ReplayRequest
{
	bool bRecord = false;
	/** Where a recording is saved; empty keeps it in memory only. */
	std::filesystem::path RecordPath;
	TOptional<model::Replay> Playback;
};

/** One level's recording or playback: counts the simulation steps, keeps the commands and compares the state. */
class ReplaySession
{
public:
	static constexpr const char* PlayerActor = "player";

	/** Asks the next levels to record or play; an empty request turns both off. */
	static void SetRequest(ReplayRequest InRequest);
	/** The request for this level: from SetRequest, else from "--record=<file>" or "--replay=<file>". Null when there is none. */
	static TUniquePtr<ReplaySession> Create(const std::string& InLevel, const std::string& InSetup);

	static bool Save(const model::Replay& InReplay, const std::filesystem::path& InPath);
	static TOptional<model::Replay> Load(const std::filesystem::path& InPath);

	bool IsPlayback() const { return static_cast<bool>(Playback); }
	std::uint64_t GetSeed() const { return Seed; }
	float GetStepSeconds() const { return StepSeconds; }
	std::uint32_t GetTick() const { return Tick; }
	std::uint32_t GetFirstMismatch() const { return Playback ? Playback->GetFirstMismatch() : 0; }
	const model::Replay& GetRecording() const { return Recorder.GetReplay(); }

	void BeginPlayback(model::ReplayPlayer::CommandSink InSink);
	/** Starts the next step; during playback its commands are sent now. */
	void BeginStep();
	void Record(model::ECommandType InCommand);
	/** Keeps (or compares) the state every CheckInterval steps. */
	bool IsCheckStep() const { return Tick % model::ReplayRecorder::CheckInterval == 0; }
	void Check(std::uint64_t InHash);
	/** Writes the recording to its file, if it has one. */
	void Finish();

private:
	std::uint64_t Seed = 0;
	float StepSeconds = 0.0f;
	std::uint32_t Tick = 0;
	bool bRecording = false;
	std::filesystem::path RecordPath;
	model::ReplayRecorder Recorder;
	TOptional<model::Replay> Source;
	TUniquePtr<model::ReplayPlayer> Playback;
};
} // namespace game
