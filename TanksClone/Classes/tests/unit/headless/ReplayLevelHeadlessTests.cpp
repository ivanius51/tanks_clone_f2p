#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/ReplayLevelHeadlessTests.h"

#include <filesystem>
#include <system_error>

#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/level/LevelLoader.h"
#include "game/level/LevelRunner.h"
#include "game/objects/Vehicle.h"
#include "game/replay/ReplaySession.h"
#include "model/replay/Replay.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/HeadlessWorld.h"

namespace game::tests
{
void AddReplayLevelHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("LevelRunner recording: a run closed before its end is saved in the folder, with its level, and reads back", [](TestContext& InContext)
		{
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), Level), "loads");
		const std::filesystem::path Folder = std::filesystem::temp_directory_path() / "tanks_runner_replays";
		std::error_code Error;
		std::filesystem::remove_all(Folder, Error);
		HeadlessWorld World;
		std::filesystem::path Saved;
		{
			LevelRunner Runner;
			Runner.SetLevelIndex(0);
			Runner.StartRecording(0, Folder);
			const ResourceManifest Manifest;
			const bool bStarted = Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), World.GetLayer(), true);
			InContext.Expect(bStarted, "starts");
			for (int Frame = 0; bStarted && Frame < 300; ++Frame)
			{
				Runner.Step(1.0f / 60.0f);
			}
			Runner.StopRecording();
			Saved = Runner.GetRecordingPath();
			HeadlessWorld::DestroyAll();
		}
		GameContext::Get<ObjectsFactory>().ClearPool();
		InContext.Expect(!Saved.empty() && std::filesystem::exists(Saved), "a file was written");
		const TOptional<model::Replay> Loaded = ReplaySession::Load(Saved);
		InContext.Expect(Loaded.Has(), "it reads back");
		if (Loaded.Has())
		{
			InContext.ExpectEqual(static_cast<int>(Loaded.Get().Frames.Size()), 300, "every frame is in it");
			InContext.Expect(!Loaded.Get().Preconditions.LevelData.empty(), "the level is in it, so the game can play it alone");
			InContext.ExpectEqual(Loaded.Get().Preconditions.LevelIndex, 0, "it names the level");
		}
		std::filesystem::remove_all(Folder, Error); });

	InSuite.Add("LevelRunner: a level runs to its end with no window, no atlases and a bot, on views that draw nothing", [](TestContext& InContext)
		{
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), Level), "loads");
		HeadlessWorld World;
		{
			LevelRunner Runner;
			const ResourceManifest Manifest;
			const bool bStarted = Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), World.GetLayer(), true);
			InContext.Expect(bStarted, "starts");
			InContext.Expect(bStarted && Runner.GetPlayer() != nullptr, "the player's tank stands");
			const float Seconds = bStarted ? Runner.RunUntilFinished(1.0f / 30.0f, 60.0f) : 0.0f;
			InContext.Expect(Seconds > 1.0f, "time passes");
			InContext.Expect(Runner.GetSession().Kills > 0 || Runner.IsFinished(), "enemies fall or the level ends");
			// Leave nothing of this run behind for the tests after it.
			HeadlessWorld::DestroyAll();
		} });
}
} // namespace game::tests
