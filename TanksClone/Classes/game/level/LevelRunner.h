#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/GameSession.h"
#include "game/ai/PlayerBot.h"
#include "game/level/BattleDirector.h"
#include "game/level/LevelBuilder.h"
#include "game/level/LevelLoader.h"
#include "game/level/LevelSimulation.h"
#include "game/replay/ReplaySession.h"
#include "game/objects/GameObjectFwd.h"
#include "model/combat/LevelOutcome.h"
#include "ports/IViewFactory.h"
#include "templates/TUniquePtr.h"

namespace game
{
/**
 * A level that runs with no scene: it builds the map, puts the player's tank in, starts the waves and the script, and steps
 * them with a plain loop. The caller sets the object factory's view factory first (the null one for a run with no engine at
 * all) and gives the layer the views go in. A bot can drive the player. Engine free.
 */
class LevelRunner
{
public:
	LevelRunner();

	/**
	 * Records the run (call before Start): the seed, every frame's length and the player's commands, as the scene does, so the
	 * file plays back in the real game. InSeed 0 takes the time as the seed. A test-run recording: the level is not stored, the player gives it again.
	 */
	void StartRecording(std::uint64_t InSeed = 0, const std::filesystem::path& InFolder = std::filesystem::path());
	/** Ends a recording that was not finished by the level (the window was closed); it is saved like one that was. */
	void StopRecording();
	/** Where the finished recording went; empty until it was saved (or without a folder). */
	std::filesystem::path GetRecordingPath() const { return Replay ? Replay->GetSavedPath() : std::filesystem::path(); }
	/** The recording so far, or null when the run is not recorded. */
	const model::Replay* GetRecording() const { return Replay ? &Replay->GetRecording() : nullptr; }

	/** Builds the whole level and starts it; false when the level does not build. */
	/** InLevelIndex is the built-in level the recording names (-1: none), so the game can list it. */
	void SetLevelIndex(const int InIndex) { LevelIndex = InIndex; }
	bool Start(const LevelData& InLevel, const std::string& InTileset, ports::FViewLayer InWorld, bool bInWithBot);

	/** One frame: objects, bot, waves and script, loot. Does nothing once the level has ended. */
	void Step(float InDelta);

	/** Steps by InFrame until the level ends or InLimit seconds pass; returns the seconds run. */
	float RunUntilFinished(float InFrame, float InLimit);

	/**
	 * The level as text, one character per tile, top row first: what stands there now (# wall, P the player, E an enemy, o a bullet,
	 * + a pickup) over the tile the level was built from (. is empty). A header line gives the time, kills and health.
	 * Cells are separated by InDelimiter (a tab pastes into a spreadsheet) and padded to InCellWidth when it is set (for a console).
	 */
	std::string DescribeMap(char InDelimiter = ',', int InCellWidth = 0) const;

	/**
	 * The same fingerprint the scene makes of a frame: every tank, bullet, wall and pickup (place and health) and the random state.
	 * With InSession it covers each seat's score and kills too; not coins, which only real levels pay.
	 */
	static std::uint64_t ComputeStateHash(const model::GameSession* InSession = nullptr);

	/** Makes the bot write its decisions to its log file, as a test run of the scene does. */
	void SetBotDebug(bool bInOn)
	{
		if (Bot)
		{
			Bot->SetDebug(bInOn);
		}
	}
	/** Scales enemies and wave sizes by the chosen difficulty, as a level played from the menu does. Call before Start. */
	void ScaleByDifficulty() { bScaleDifficulty = true; }
	const PlayerBot* GetBot() const { return Bot.Get(); }

	bool IsFinished() const { return Outcome.IsFinished(); }
	bool WasWon() const { return Outcome.WasWon(); }
	const model::RectF& GetPlayfield() const { return Playfield; }
	/**
	 * How many timed events each frame runs (frame 1 first), as a recording holds them: the scene's frame budget makes that count vary
	 * with the machine, and a run that follows the counts plays the same game. Frames past the end run all that is due.
	 */
	void SetDueEventCounts(std::vector<std::uint32_t> InCounts) { DueEventCounts = std::move(InCounts); }
	float GetElapsed() const { return Elapsed; }
	const model::GameSession& GetSession() const { return Session; }
	const Vehicle* GetPlayer() const { return Player; }

private:
	bool bScaleDifficulty{ false };
	void Finish(bool bInWon);

	LevelData Level;
	model::RectF Playfield;
	model::GameSession Session;
	model::LevelOutcome Outcome;
	TUniquePtr<EnemySpawner> Spawner;
	TUniquePtr<SceneScript> Script;
	LevelSimulation Sim;
	BattleDirector Director;
	TUniquePtr<LevelBuilder> Builder;
	TUniquePtr<PlayerBot> Bot;
	TUniquePtr<ReplaySession> Replay;
	bool bRecordWanted{ false };
	std::uint64_t RecordSeed{ 0 };
	std::filesystem::path RecordFolder;
	int LevelIndex{ -1 };
	ports::FViewLayer World;
	Vehicle* Player{ nullptr };
	float Elapsed{ 0.0f };
	std::vector<std::uint32_t> DueEventCounts;
	std::size_t FrameIndex{ 0 };
};
} // namespace game
