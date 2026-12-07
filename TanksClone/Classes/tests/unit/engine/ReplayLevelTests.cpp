#include "tests/unit/engine/ReplayLevelTests.h"

#include <filesystem>
#include <string>

#include "core/GameContext.h"
#include "core/ObjectCast.h"
#include "game/level/LevelLoader.h"
#include "game/replay/ReplaySession.h"
#include "platform/cocos/CocosClockDriver.h"
#include "scenes/GameScene.h"
#include "scenes/SceneUtils.h"
#include "tests/framework/TestFramework.h"
#include "view/cocos/HeadlessVisuals.h"

namespace game::tests
{
namespace
{
	constexpr int Steps = 1200;

	struct RunResult
	{
		bool bRan = false;
		std::uint64_t Hash = 0;
		std::uint32_t Mismatch = 0;
		model::Replay Recording;
	};

	// Frame times that differ from the step show that playback does not depend on the frame rate.
	RunResult RunLevel(const LevelData& InLevel, const bool bInWithBot, const float InFrameSeconds)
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
		for (int Frame = 0; Session && Frame < Steps * 4 && Session->GetTick() < Steps; ++Frame)
		{
			Driver.update(InFrameSeconds);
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
}

void AddReplayLevelTests(TestSuite& InSuite)
{
	InSuite.Add("Replay: a level played back without the bot ends in the same state", [](TestContext& InContext)
		{
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(1), Level), "level 2 loads");

		const bool bWasHeadless = view::cocos::AreVisualsHeadless();
		view::cocos::SetHeadlessVisuals(true);
		ReplayRequest Record;
		Record.bRecord = true;
		ReplaySession::SetRequest(Record);
		const RunResult Recorded = RunLevel(Level, true, model::FixedStep::DefaultSeconds);

		const std::filesystem::path File = std::filesystem::temp_directory_path() / "tanks_unit_test.replay";
		InContext.Expect(ReplaySession::Save(Recorded.Recording, File), "the recording is saved");
		ReplayRequest Playback;
		Playback.Playback = ReplaySession::Load(File);
		InContext.Expect(Playback.Playback.Has(), "and loaded");
		ReplaySession::SetRequest(Playback);
		const RunResult Played = RunLevel(Level, false, 1.0f / 37.0f);
		ReplaySession::SetRequest(ReplayRequest());
		view::cocos::SetHeadlessVisuals(bWasHeadless);
		std::filesystem::remove(File);

		InContext.Expect(Recorded.bRan && Played.bRan, "both runs happened");
		InContext.Expect(!Recorded.Recording.Commands.Steps.IsEmpty(), "the bot's commands were recorded");
		InContext.Expect(Recorded.Recording.Commands.Steps.Size() < Steps, "only commands that did something are kept");
		InContext.Expect(Recorded.Recording.Checks.Size() >= 19, "the state was noted once a second");
		InContext.ExpectEqual(Played.Mismatch, 0u, "no step differs"); });
}
} // namespace game::tests
