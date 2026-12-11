#include "services/ProfileManager.h"
#include "tests/unit/engine/ReplayLevelTests.h"

#include <filesystem>
#include <string>

#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "game/control/CommandsManager.h"
#include "core/ObjectCast.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/headless/NullView.h"
#include "game/level/LevelLoader.h"
#include "game/level/LevelRunner.h"
#include "core/GameConstants.h"
#include "view/cocos/CocosViewFactory.h"
#include "game/objects/Vehicle.h"
#include "game/replay/ReplaySession.h"
#include "platform/cocos/CocosClockDriver.h"
#include "scenes/GameScene.h"
#include "scenes/SceneUtils.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/engine/UnitTestHelpers.h"
#include "view/cocos/HeadlessVisuals.h"

namespace game::tests
{
namespace
{
	constexpr std::uint32_t Steps = 1200;

	struct RunResult
	{
		bool bRan = false;
		std::uint64_t Hash = 0;
		std::uint32_t Mismatch = 0;
		model::Replay Recording;
	};

	// Frame times that differ from the step show that playback does not depend on the frame rate.
	RunResult RunLevel(const LevelData& InLevel, const bool bInWithBot, const float InFrameSeconds, const bool bInSlowMotion = false)
	{
		RunResult Result;
		auto* const Scene = CheckedCast<view::cocos::GameScene>(view::cocos::GameScene::CreateForTest(InLevel, bInWithBot));
		if (!Scene)
		{
			return Result;
		}
		Scene->retain();
		Scene->onEnter();
		view::cocos::CocosClockDriver& Driver = GameContext::Get<view::cocos::CocosClockDriver>();
		const ReplaySession* const Session = Scene->GetReplaySession();
		for (std::uint32_t Frame = 0; Session && Frame < Steps * 4 && Session->GetTick() < Steps; ++Frame)
		{
			// Slow motion now and then, and uneven frames like a real display.
			if (bInSlowMotion && Frame % 300 == 100)
			{
				GameContext::Get<CommandsManager>().AddCommand(ECommandType::SlowMotion, EObjectType::Vehicle);
			}
			Driver.update(InFrameSeconds * (Frame % 7 == 0 ? 2.0f : 1.0f));
		}
		if (Session)
		{
			Result.bRan = true;
			Result.Hash = Scene->ComputeStateHash();
			Result.Mismatch = Session->GetFirstMismatch();
			Result.Recording = Session->GetRecording();
		}
		Scene->onExit();
		Scene->cleanup();
		Scene->release();
		return Result;
	}

	/** A level opened as the menu does it: difficulty applied and recorded to the replay folder. */
	RunResult RunRealLevel(const int InIndex, const bool bInPress, std::filesystem::path& OutSaved)
	{
		RunResult Result;
		auto* const Scene = CheckedCast<view::cocos::GameScene>(view::cocos::GameScene::CreateScene(InIndex));
		if (!Scene)
		{
			return Result;
		}
		Scene->retain();
		Scene->onEnter();
		view::cocos::CocosClockDriver& Driver = GameContext::Get<view::cocos::CocosClockDriver>();
		const ReplaySession* const Session = Scene->GetReplaySession();
		const ECommandType Presses[] = { ECommandType::MoveForward, ECommandType::Shoot, ECommandType::MoveLeft, ECommandType::StartFiring, ECommandType::StopFiring, ECommandType::MoveRight, ECommandType::Stop };
		for (std::uint32_t Frame = 0; Session && Frame < 1800 && Session->GetTick() < 600; ++Frame)
		{
			if (bInPress && Frame % 23 == 0)
			{
				// To the player only, as keys are: enemies are not recorded.
				if (const Vehicle* const Player = GameContext::GetPlayer())
				{
					GameContext::Get<CommandsManager>().AddCommand(Presses[(Frame / 23) % std::size(Presses)], Player->GetName().View());
				}
			}
			Driver.update(1.0f / 75.0f);
		}
		if (Session)
		{
			Result.bRan = true;
			Result.Hash = Scene->ComputeStateHash();
			Result.Mismatch = Session->GetFirstMismatch();
		}
		Scene->onExit();
		if (Session)
		{
			Result.Recording = Session->GetRecording();
			OutSaved = Session->GetSavedPath();
		}
		Scene->cleanup();
		Scene->release();
		return Result;
	}
}

void AddReplayLevelTests(TestSuite& InSuite)
{
	InSuite.Add("LevelRunner: a level runs to its end with no window, no atlases and a bot, on views that draw nothing", [](TestContext& InContext)
		{
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), Level), "loads");
		headless::NullViewFactory NullViews(TileSize);
		GameContext::Get<ObjectsFactory>().SetViewFactory(NullViews);
		{
			LevelRunner Runner;
			const ResourceManifest Manifest;
			const bool bStarted = Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), NullViews.GetLayer(), true);
			InContext.Expect(bStarted, "starts");
			InContext.Expect(bStarted && Runner.GetPlayer() != nullptr, "the player's tank stands");
			const float Seconds = bStarted ? Runner.RunUntilFinished(1.0f / 30.0f, 60.0f) : 0.0f;
			InContext.Expect(Seconds > 1.0f, "time passes");
			InContext.Expect(Runner.GetSession().Kills > 0 || Runner.IsFinished(), "enemies fall or the level ends");
			// Leave nothing of this run behind for the tests after it.
			TArray<FGameObjectHandle> Left;
			GameContext::Get<ObjectsFactory>().FindObjectIf([&Left](const FGameObjectHandle& InObject)
				{
					Left.PushBack(InObject);
					return false; });
			for (FGameObjectHandle& Object : Left)
			{
				if (Object)
				{
					Object->Destroy();
				}
			}
		}
		GameContext::Get<ObjectsFactory>().SetViewFactory(GameContext::Get<view::cocos::CocosViewFactory>()); });


	InSuite.Add("Replay: a real level records itself and plays back from the file, whatever level is opened", [](TestContext& InContext)
		{
		const bool bWasHeadless = view::cocos::AreVisualsHeadless();
		view::cocos::SetHeadlessVisuals(true);
		ReplaySession::SetRequest(ReplayRequest());
		std::filesystem::path Saved;
		const RunResult Recorded = RunRealLevel(0, true, Saved);
		InContext.Expect(Recorded.bRan && !Saved.empty() && std::filesystem::exists(Saved), "saved without being asked");
		InContext.Expect(!Recorded.Recording.Preconditions.LevelData.empty() && !Recorded.Recording.Preconditions.Difficulty.empty(), "with its preconditions");

		ReplayRequest Playback;
		Playback.Playback = ReplaySession::Load(Saved);
		if (Playback.Playback.Has())
		{
			ReplaySession::SetRequest(Playback);
			std::filesystem::path Unused;
			const RunResult Played = RunRealLevel(1, false, Unused);
			InContext.ExpectEqual(Played.Mismatch, 0u, "no step differs");
			InContext.Expect(Played.Hash == Recorded.Hash, "the same final state");
			InContext.Expect(Unused.empty(), "watching records nothing");
		}
		InContext.Expect(Playback.Playback.Has(), "loads");
		std::error_code Error;
		std::filesystem::remove(Saved, Error);
		view::cocos::SetHeadlessVisuals(bWasHeadless); });

	InSuite.Add("Replay: every built-in level survives being stored in a replay", [](TestContext& InContext)
		{
		for (int Index = 0; Index < LevelLoader::GetBuiltinCount(); ++Index)
		{
			LevelData Original;
			LevelData Restored;
			InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(Index), Original), "loads");
			const std::string Stored = LevelLoader::ToJson(Original);
			InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Stored, "replay_level") && LevelLoader::Load("replay_level", Restored), "reads back");
			InContext.Expect(LevelLoader::ToJson(Restored) == Stored, "and is the same level");
		} });

	InSuite.Add("Replay: a level played back without the bot ends in the same state", [](TestContext& InContext)
		{
		auto& CurrentProfile = GameContext::Get<ProfileManager>().Get();
		const auto Saved = CurrentProfile.Upgrades;
		CurrentProfile.Upgrades["slow_motion"] = 1;
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(1), Level), "level 2 loads");

		const bool bWasHeadless = view::cocos::AreVisualsHeadless();
		view::cocos::SetHeadlessVisuals(true);
		ReplayRequest Record;
		Record.bRecord = true;
		ReplaySession::SetRequest(Record);
		const RunResult Recorded = RunLevel(Level, true, 1.0f / 90.0f, true);

		const std::filesystem::path File = std::filesystem::temp_directory_path() / "tanks_unit_test.replay";
		InContext.Expect(ReplaySession::Save(Recorded.Recording, File), "the recording is saved");
		ReplayRequest Playback;
		Playback.Playback = ReplaySession::Load(File);
		InContext.Expect(Playback.Playback.Has(), "and loaded");
		ReplaySession::SetRequest(Playback);
		// Other frame lengths than recorded, as at another playback speed.
		const RunResult Played = RunLevel(Level, false, 1.0f / 200.0f);
		ReplaySession::SetRequest(ReplayRequest());
		view::cocos::SetHeadlessVisuals(bWasHeadless);
		std::filesystem::remove(File);

		InContext.Expect(Recorded.bRan && Played.bRan, "both runs happened");
		InContext.Expect(!Recorded.Recording.Commands.Steps.IsEmpty(), "the bot's commands were recorded");
		InContext.Expect(Recorded.Recording.Commands.Steps.Size() < Steps, "only commands that did something are kept");
		InContext.Expect(Recorded.Recording.Checks.Size() >= 5, "the state was noted regularly");
		bool bSlowed = false;
		for (const model::ScriptStep& Step : Recorded.Recording.Commands.Steps)
		{
			bSlowed = bSlowed || Step.Command == ECommandType::SlowMotion;
		}
		InContext.Expect(bSlowed, "slow motion was recorded");
		InContext.ExpectEqual(Played.Mismatch, 0u, "no step differs"); 
		CurrentProfile.Upgrades = Saved; });
}
} // namespace game::tests
