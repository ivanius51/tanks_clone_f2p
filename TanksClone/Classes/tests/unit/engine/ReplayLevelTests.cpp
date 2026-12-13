#include "services/ProfileManager.h"
#include "tests/unit/engine/ReplayLevelTests.h"

#include <cstdlib>
#include <filesystem>
#include <utility>
#include <tuple>
#include <vector>
#include <string>

#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "model/base/Log.h"
#include "model/base/Random.h"
#include "model/replay/Replay.h"
#include "game/control/CommandsManager.h"
#include "core/ObjectCast.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/headless/NullView.h"
#include "game/level/LevelLoader.h"
#include "game/level/LevelRunner.h"
#include "game/objects/MovableObject.h"
#include "core/GameConstants.h"
#include "view/cocos/CocosViewFactory.h"
#include "game/objects/Vehicle.h"
#include "game/replay/ReplaySession.h"
#include "ports/IInputSource.h"
#include "services/InputManager.h"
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
	constexpr std::uint32_t Steps{ 1200 };

	struct RunResult
	{
		bool bRan{ false };
		std::uint64_t Hash{ 0 };
		std::uint32_t Mismatch{ 0 };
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
		view::cocos::CocosClockDriver& Driver{ GameContext::Get<view::cocos::CocosClockDriver>() };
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
		view::cocos::CocosClockDriver& Driver{ GameContext::Get<view::cocos::CocosClockDriver>() };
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

	/** What a frame looks like from outside: enough to see where two runs of one level part. */
	struct Snapshot
	{
		int Kills{ 0 };
		int Tanks{ 0 };
		float PlayerX{ 0.0f };
		float PlayerY{ 0.0f };
		std::uint64_t Hash{ 0 };
		std::string Detail;
		std::uint64_t RandomState{ 0 };
		int Walls{ 0 };
		int WallHealth{ 0 };
		std::string WallSpots;
		// The level is over: the scene keeps ticking its clock after that (a spawn that was under way still lands), the runner stops.
		bool bFinished{ false };
	};

	Snapshot TakeSnapshot(const model::GameSession& InSession)
	{
		Snapshot Result;
		Result.Kills = InSession.Kills;
		GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&Result](Vehicle& InTank)
			{
				++Result.Tanks;
				if (InTank.GetTeam() == ETeam::Player)
				{
					Result.PlayerX = InTank.GetPosition().X;
					Result.PlayerY = InTank.GetPosition().Y;
				} });
		// Like the scene's own hash, but without objects that are being removed: the scene's node leaves a frame later than a view with no node does, which changes nothing in the play.
		model::StateHash Hash;
		for (const EObjectType Type : { EObjectType::Vehicle, EObjectType::Bullet, EObjectType::Wall, EObjectType::Pickup })
		{
			GameContext::Get<ObjectsFactory>().ForEachObject(Type, [&Hash](const FGameObjectHandle& InObject)
				{
					if (InObject->IsDestroying())
					{
						return;
					}
					Hash.AddFloat(InObject->GetPosition().X);
					Hash.AddFloat(InObject->GetPosition().Y);
					Hash.AddFloat(InObject->GetRotation());
					Hash.Add(static_cast<std::uint64_t>(InObject->GetHealth())); });
		}
		Hash.Add(model::GameRandom().GetState());
		Result.Hash = Hash.Get();
		Result.RandomState = model::GameRandom().GetState();
		GameContext::Get<ObjectsFactory>().ForEachObject(EObjectType::Wall, [&Result](const FGameObjectHandle& InObject)
			{
				if (InObject->IsDestroying())
				{
					return;
				}
				++Result.Walls;
				Result.WallHealth += InObject->GetHealth();
				Result.WallSpots += std::to_string(static_cast<int>(InObject->GetPosition().X)) + "," + std::to_string(static_cast<int>(InObject->GetPosition().Y)) + ":" + std::to_string(InObject->GetHealth()) + " "; });
		GameContext::Get<ObjectsFactory>().ForEachObject(EObjectType::Wall, [&Result](const FGameObjectHandle& InObject)
			{
				if (Result.Detail.empty() && InObject->GetVisual())
				{
					Result.Detail += "wall " + std::string(InObject->GetName().View()) + " vis " + std::to_string(InObject->GetVisual()->GetSize().X) + "x" + std::to_string(InObject->GetVisual()->GetSize().Y) + " sc " + std::to_string(InObject->GetVisual()->GetScale().X) + "; ";
				} });
		for (const EObjectType Type : { EObjectType::Vehicle, EObjectType::Bullet, EObjectType::Pickup })
		{
			GameContext::Get<ObjectsFactory>().ForEachObject(Type, [&Result](const FGameObjectHandle& InObject)
				{ if (InObject->IsDestroying()) { return; } Result.Detail += std::string(InObject->GetName().View()) + "r" + std::to_string(InObject->GetRotation()) + (ObjectCast<MovableObject>(InObject) && ObjectCast<MovableObject>(InObject)->IsTurning() ? "T" : "") + "@" + std::to_string(InObject->GetPosition().X) + "," + std::to_string(InObject->GetPosition().Y) + " hp" + std::to_string(InObject->GetHealth()) + " vis " + (InObject->GetVisual() ? std::to_string(InObject->GetVisual()->GetSize().X) + "x" + std::to_string(InObject->GetVisual()->GetSize().Y) + " sc " + std::to_string(InObject->GetVisual()->GetScale().X) + "," + std::to_string(InObject->GetVisual()->GetScale().Y) : std::string("none")) + "; "; });
		}
		return Result;
	}

	constexpr int ParitySeconds{ 20 };

	/** The level in the real scene with plain (size-only) visuals, a snapshot every second; returns the seed the scene took. */
	std::uint64_t RunSceneForParity(const LevelData& InLevel, TArray<Snapshot>& OutSnapshots, model::Replay& OutRecording)
	{
		// Pooled shells of earlier tests (or of the run before) carry what those games left in them.
		GameContext::Get<ObjectsFactory>().ClearPool();
		std::uint64_t Seed{ 0 };
		auto* const Scene = CheckedCast<view::cocos::GameScene>(view::cocos::GameScene::CreateForTest(InLevel, true));
		if (!Scene)
		{
			return Seed;
		}
		Scene->retain();
		Scene->onEnter();
		view::cocos::CocosClockDriver& Driver{ GameContext::Get<view::cocos::CocosClockDriver>() };
		if (const ReplaySession* const Session = Scene->GetReplaySession())
		{
			Seed = Session->GetSeed();
		}
		OutSnapshots.PushBack(TakeSnapshot(Scene->GetSession()));
		for (int Frame = 1; Frame <= ParitySeconds * 60; ++Frame)
		{
			Driver.update(1.0f / 60.0f);
			OutSnapshots.PushBack(TakeSnapshot(Scene->GetSession()));
			OutSnapshots.Back().bFinished = Scene->IsFinished();
		}
		if (const ReplaySession* const Session = Scene->GetReplaySession())
		{
			OutRecording = Session->GetRecording();
		}
		Scene->onExit();
		Scene->cleanup();
		Scene->release();
		return Seed;
	}
}

void AddReplayLevelTests(TestSuite& InSuite)
{
	InSuite.Add("LevelRunner parity: the same level and seed play out like the real scene for the whole 20 seconds", [](TestContext& InContext)
		{
		// Fixed runs, so a failure plays again: level and seed. The last ones diverged under random seeds (before the scene was given an unlimited event budget).
		// Still open: these seeds diverge in some runs of the test program and not in others (970766021865900 at frame 1131, 971414714486400 at 828, 971429666303400 at 1151),
		// always by the player's command coming a different frame (or the opposite way) in the scene. The bot's own timers are the same in both; the cause is not found
		// (a timed event kept inside a frame budget was one: the runner now follows the scene's counts, the timer manager no longer budgets its timed events).
		// Replay one with TANKS_PARITY_SEED=<seed> TANKS_PARITY_LEVEL=2.
		// TANKS_PARITY_SEED=<seed> (and TANKS_PARITY_LEVEL=<1-based>, TANKS_PARITY_ALLY=1 for an ally) runs just that one.
		// The last two are levels 1 and 2 with the AI ally put in from the start (its bot runs inside its own tank, so both paths must play it alike).
		std::vector<std::tuple<int, std::uint64_t, bool>> Runs = { { 0, 1001, false }, { 1, 1002, false }, { 0, 1003, false }, { 1, 1004, false },
			{ 1, 970232583332400ull, false }, { 1, 970581797860900ull, false }, { 1, 970814875774400ull, false }, { 0, 1005, true }, { 1, 1006, true } };
		if (const char* const Own = std::getenv("TANKS_PARITY_SEED"))
		{
			const char* const OwnLevel = std::getenv("TANKS_PARITY_LEVEL");
			Runs = { { OwnLevel ? std::max(0, std::atoi(OwnLevel) - 1) : 0, std::strtoull(Own, nullptr, 10), std::getenv("TANKS_PARITY_ALLY") != nullptr && std::string_view(std::getenv("TANKS_PARITY_ALLY")) != "0" } };
		}
		for (const auto& [LevelNumber, FixedSeed, bWithAlly] : Runs)
		{
		const bool bWasHeadless{ view::cocos::AreVisualsHeadless() };
		view::cocos::SetHeadlessVisuals(true);
		ReplayRequest Record;
		Record.bRecord = true;
		Record.Seed.Set(FixedSeed);
		ReplaySession::SetRequest(Record);
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(LevelNumber), Level), "loads");
		Level.bAlly = bWithAlly;
		TArray<Snapshot> Real;
		model::Replay SceneRecording;
		model::Replay FastRecording;
		const std::uint64_t Seed{ RunSceneForParity(Level, Real, SceneRecording) };
		view::cocos::SetHeadlessVisuals(bWasHeadless);

		TArray<Snapshot> Fast;
		headless::NullViewFactory NullViews(TileSize);
		GameContext::Get<ObjectsFactory>().SetViewFactory(NullViews);
		{
			GameContext::Get<ObjectsFactory>().ClearPool();
			model::GameRandom().SetSeed(Seed);
			LevelRunner Runner;
			Runner.StartRecording(Seed);
			// The scene puts timed events off to the next frame when they take long (its budget); the runner is given the counts the scene ran, as a playback is.
			std::vector<std::uint32_t> Counts;
			for (const model::ReplayFrame& Frame : SceneRecording.Frames)
			{
				Counts.push_back(Frame.DueEvents);
			}
			Runner.SetDueEventCounts(std::move(Counts));
			const ResourceManifest Manifest;
			const bool bStarted{ Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), NullViews.GetLayer(), true) };
			InContext.Expect(bStarted, "the runner starts");
			if (bStarted)
			{
				Runner.SetBotDebug(true);
				Fast.PushBack(TakeSnapshot(Runner.GetSession()));
				for (int Frame = 1; Frame <= ParitySeconds * 60; ++Frame)
				{
					Runner.Step(1.0f / 60.0f);
					Fast.PushBack(TakeSnapshot(Runner.GetSession()));
					Fast.Back().bFinished = Runner.IsFinished();
				}
			}
			if (const model::Replay* const Made = Runner.GetRecording())
			{
				FastRecording = *Made;
			}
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
			headless::NullObjectVisual::FlushPendingDetaches();
		}
		GameContext::Get<ObjectsFactory>().SetViewFactory(GameContext::Get<view::cocos::CocosViewFactory>());

		// Report the first second where they differ, and what differs.
		std::string Table;
		int FirstDifferent{ -1 };
		int FirstSecond{ -1 };
		std::string Why;
		for (size_t Second = 0; Second < Real.Size() && Second < Fast.Size(); ++Second)
		{
			const Snapshot& A{ Real[Second] };
			const Snapshot& B{ Fast[Second] };
			if (Second > 0 && Real[Second - 1].bFinished && Fast[Second - 1].bFinished)
			{
				break;
			}
			if (FirstDifferent < 0 && A.bFinished != B.bFinished)
			{
				FirstDifferent = static_cast<int>(Second);
				Why = "one of them finished and the other did not";
			}
			if (FirstDifferent < 0 && A.Hash != B.Hash)
			{
				FirstDifferent = static_cast<int>(Second);
				FirstSecond = static_cast<int>(Second) / 60;
				Why = std::string(A.RandomState != B.RandomState ? "random state " : "") + (A.Walls != B.Walls ? "wall count " + std::to_string(A.Walls) + "/" + std::to_string(B.Walls) + " " : "") + (A.WallSpots != B.WallSpots ? "walls differ: " + A.WallSpots + " / " + B.WallSpots + " " : "") + (A.WallHealth != B.WallHealth ? "wall health " + std::to_string(A.WallHealth) + "/" + std::to_string(B.WallHealth) + " " : "");
			}
			if (Second % 60 != 0 || (Second / 60 >= 6 && (Second / 60) % 5 != 0))
			{
				continue;
			}
			if (true)
			{
				Table += " | " + std::to_string(Second / 60) + "s scene kills " + std::to_string(A.Kills) + " tanks " + std::to_string(A.Tanks) + " p " + std::to_string(static_cast<int>(A.PlayerX)) + "," + std::to_string(static_cast<int>(A.PlayerY))
					+ " fast kills " + std::to_string(B.Kills) + " tanks " + std::to_string(B.Tanks) + " p " + std::to_string(static_cast<int>(B.PlayerX)) + "," + std::to_string(static_cast<int>(B.PlayerY));
			}
		}
		std::string Detail;
		if (FirstDifferent >= 0)
		{
			// What the two games were given: the length and the timed events of every frame, and the player's commands.
			for (size_t Index = 0; Index < SceneRecording.Frames.Size() && Index < FastRecording.Frames.Size(); ++Index)
			{
				if (SceneRecording.Frames[Index].Microseconds != FastRecording.Frames[Index].Microseconds || SceneRecording.Frames[Index].DueEvents != FastRecording.Frames[Index].DueEvents)
				{
					Detail += " || frame " + std::to_string(Index + 1) + " scene us " + std::to_string(SceneRecording.Frames[Index].Microseconds) + " events " + std::to_string(SceneRecording.Frames[Index].DueEvents)
						+ " fast us " + std::to_string(FastRecording.Frames[Index].Microseconds) + " events " + std::to_string(FastRecording.Frames[Index].DueEvents);
					for (size_t Near = Index > 3 ? Index - 3 : 0; Near < Index + 4 && Near < SceneRecording.Frames.Size() && Near < FastRecording.Frames.Size(); ++Near)
					{
						Detail += " [" + std::to_string(Near + 1) + ": " + std::to_string(SceneRecording.Frames[Near].DueEvents) + "/" + std::to_string(FastRecording.Frames[Near].DueEvents) + "]";
					}
					break;
				}
			}
			const auto OneLine = [](std::string InText)
			{
				for (char& Letter : InText)
				{
					if (Letter == '\n' || Letter == '\r' || Letter == '\t')
{
						Letter = ' ';
					}
				}
				return InText;
			};
			const std::string SceneCommands{ OneLine(SceneRecording.Commands.ToJson().ToString()) };
			const std::string FastCommands{ OneLine(FastRecording.Commands.ToJson().ToString()) };
			size_t At{ 0 };
			while (At < SceneCommands.size() && At < FastCommands.size() && SceneCommands[At] == FastCommands[At])
			{
				++At;
			}
			Detail += " || commands " + std::string(At == SceneCommands.size() && At == FastCommands.size() ? "equal" : "differ at " + std::to_string(At) + ": scene ..." + SceneCommands.substr(At > 60 ? At - 60 : 0, 140) + " fast ..." + FastCommands.substr(At > 60 ? At - 60 : 0, 140));
			for (size_t Extra = 1; Extra <= 4 && static_cast<size_t>(FirstDifferent) + Extra < Real.Size() && static_cast<size_t>(FirstDifferent) + Extra < Fast.Size(); ++Extra)
			{
				Detail += " || +" + std::to_string(Extra) + " scene: " + Real[static_cast<size_t>(FirstDifferent) + Extra].Detail + " fast: " + Fast[static_cast<size_t>(FirstDifferent) + Extra].Detail;
			}
			for (int Back = 8; Back >= 1; --Back)
			{
				const size_t Frame{ static_cast<size_t>(std::max(0, FirstDifferent - Back)) };
				if (Frame < Real.Size() && Frame < Fast.Size())
				{
					const auto Player = [](const std::string& InDetail)
					{
						const size_t From = InDetail.find("PLAYER");
						return From == std::string::npos ? std::string() : InDetail.substr(From, InDetail.find(';', From) - From);
					};
					Detail += " || f" + std::to_string(Frame) + " S " + Player(Real[Frame].Detail) + " F " + Player(Fast[Frame].Detail);
				}
			}
			if (FirstDifferent > 0)
			{
				Detail += " || scene before: " + Real[static_cast<size_t>(FirstDifferent - 1)].Detail + " || fast before: " + Fast[static_cast<size_t>(FirstDifferent - 1)].Detail;
			}
			Detail += " || scene: " + Real[static_cast<size_t>(FirstDifferent)].Detail + " || fast: " + Fast[static_cast<size_t>(FirstDifferent)].Detail;
		}
		// Nothing may differ: a frame, a shot or a wall that goes one step apart means the runner plays another game than the scene.
		InContext.Expect(FirstDifferent < 0, "level " + std::to_string(LevelNumber + 1) + " seed " + std::to_string(Seed) + " first parts at frame " + std::to_string(FirstDifferent) + " (second " + std::to_string(FirstSecond) + ")" + " (" + Why + ")" + Detail + Table);
		} });

	InSuite.Add("LevelRunner recording: a run with no engine plays back in the real scene without a difference", [](TestContext& InContext)
		{
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), Level), "loads");
		model::Replay Recording;
		std::uint64_t EndHash{ 0 };
		headless::NullViewFactory NullViews(TileSize);
		GameContext::Get<ObjectsFactory>().SetViewFactory(NullViews);
		{
			LevelRunner Runner;
			Runner.StartRecording();
			const ResourceManifest Manifest;
			const bool bStarted{ Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), NullViews.GetLayer(), true) };
			InContext.Expect(bStarted, "starts");
			for (std::uint32_t Frame = 0; bStarted && Frame < Steps; ++Frame)
			{
				Runner.Step(1.0f / 60.0f);
			}
			EndHash = LevelRunner::ComputeStateHash();
			if (const model::Replay* const Made = Runner.GetRecording())
			{
				Recording = *Made;
			}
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
			headless::NullObjectVisual::FlushPendingDetaches();
		}
		GameContext::Get<ObjectsFactory>().ClearPool();
		GameContext::Get<ObjectsFactory>().SetViewFactory(GameContext::Get<view::cocos::CocosViewFactory>());
		InContext.Expect(!Recording.Frames.IsEmpty(), "frames were recorded");

		const bool bWasHeadless{ view::cocos::AreVisualsHeadless() };
		view::cocos::SetHeadlessVisuals(true);
		ReplayRequest Playback;
		Playback.Playback.Set(Recording);
		ReplaySession::SetRequest(Playback);
		const RunResult Played{ RunLevel(Level, false, 1.0f / 60.0f) };
		ReplaySession::SetRequest(ReplayRequest());
		view::cocos::SetHeadlessVisuals(bWasHeadless);
		InContext.Expect(Played.bRan, "the scene plays it");
		InContext.ExpectEqual(Played.Mismatch, 0u, "no step differs");
		InContext.Expect(Played.Hash == EndHash, "the same final state as the run that made it"); });

	InSuite.Add("Co-op replay: a second player who joins, drives, fires and leaves plays back without a difference", [](TestContext& InContext)
		{
		struct FakeSource : ports::IInputSource
		{
			ButtonHandler Handler;
			void SetButtonHandler(const ButtonHandler& InHandler) override { Handler = InHandler; }
		};
		FakeSource Source;
		ports::IInputSource* const RealSource = &GameContext::Get().GetInputSource();
		GameContext::Get().SetInputSource(&Source);
		GameContext::Get<InputManager>().SetSolo();
		GameContext::Get<InputManager>().AttachSource();
		const auto Press = [&Source](const model::PadButton InButton, const bool bInPressed)
		{
			model::ButtonEvent Event;
			Event.Button = model::InputButton::FromPad(InButton, 2);
			Event.bPressed = bInPressed;
			Source.Handler(Event);
		};
		for (const bool bDown : { true, false })
		{
			// The main player is on the keyboard, whatever the tests before pressed last.
			model::ButtonEvent Key;
			Key.Button = model::InputButton::FromKey(model::Key::W);
			Key.bPressed = bDown;
			Source.Handler(Key);
		}
		const model::InputContextStack::ContextId Gameplay{ GameContext::Get<InputManager>().PushContext(model::InputContext::Gameplay) };
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), Level), "loads");
		// The guest comes with upgrades of their own; the override keeps the real profiles untouched.
		ProfileManager& Profiles{ GameContext::Get<ProfileManager>() };
		Profiles.BeginOverride("normal", {}, 0);
		Profiles.EnsureSeatProfile(1).Upgrades["max_hp"] = 3;
		model::Replay Recording;
		std::uint64_t EndHash{ 0 };
		headless::NullViewFactory NullViews(TileSize);
		GameContext::Get<ObjectsFactory>().SetViewFactory(NullViews);
		{
			LevelRunner Runner;
			Runner.StartRecording();
			const ResourceManifest Manifest;
			const bool bStarted{ Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), NullViews.GetLayer(), true) };
			InContext.Expect(bStarted, "starts");
			for (std::uint32_t Frame = 0; bStarted && Frame < Steps; ++Frame)
			{
				if (Frame == 30)
				{
					GameContext::Get<InputManager>().StartJoin();
					Press(model::PadButton::A, true);
					Press(model::PadButton::A, false);
				}
				if (Frame == 600)
				{
					Press(model::PadButton::DPadRight, true);
					Press(model::PadButton::A, true);
				}
				if (Frame == 900)
				{
					Press(model::PadButton::DPadRight, false);
					Press(model::PadButton::A, false);
				}
				if (Frame == 1000)
				{
					GameContext::Get<InputManager>().UnbindSlot(1);
				}
				Runner.Step(1.0f / 60.0f);
			}
			EndHash = LevelRunner::ComputeStateHash();
			if (const model::Replay* const Made = Runner.GetRecording())
			{
				Recording = *Made;
			}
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
			headless::NullObjectVisual::FlushPendingDetaches();
		}
		GameContext::Get<ObjectsFactory>().ClearPool();
		GameContext::Get<ObjectsFactory>().SetViewFactory(GameContext::Get<view::cocos::CocosViewFactory>());
		GameContext::Get<InputManager>().RemoveContext(Gameplay);
		GameContext::Get<InputManager>().SetSolo();
		int Joins{ 0 };
		int SecondCommands{ 0 };
		for (const auto& Step : Recording.Commands.Steps)
		{
			Joins += Step.Actor == "join2" ? 1 : 0;
			SecondCommands += Step.Actor == "player2" ? 1 : 0;
		}
		InContext.ExpectEqual(Joins, 1, "the join is recorded");
		InContext.Expect(SecondCommands > 0, "so are the second player's commands");

		InContext.Expect(Recording.FindLoadout(1, Steps) && !Recording.FindLoadout(1, Steps)->Upgrades.IsEmpty(), "and the guest's upgrades");
		// Playback takes them from the file, not from the profile.
		Profiles.EnsureSeatProfile(1).Upgrades.Clear();

		const bool bWasHeadless{ view::cocos::AreVisualsHeadless() };
		view::cocos::SetHeadlessVisuals(true);
		ReplayRequest Playback;
		Playback.Playback.Set(Recording);
		ReplaySession::SetRequest(Playback);
		const RunResult Played{ RunLevel(Level, false, 1.0f / 60.0f) };
		ReplaySession::SetRequest(ReplayRequest());
		view::cocos::SetHeadlessVisuals(bWasHeadless);
		GameContext::Get().SetInputSource(RealSource);
		GameContext::Get<InputManager>().AttachSource();
		InContext.Expect(Played.bRan, "the scene plays it");
		InContext.ExpectEqual(Played.Mismatch, 0u, "no step differs");
		InContext.Expect(Played.Hash == EndHash, "the same final state as the run that made it");
		Profiles.EndOverride(); });

	InSuite.Add("Replay: a real level records itself and plays back from the file, whatever level is opened", [](TestContext& InContext)
		{
		const bool bWasHeadless{ view::cocos::AreVisualsHeadless() };
		view::cocos::SetHeadlessVisuals(true);
		ReplaySession::SetRequest(ReplayRequest());
		std::filesystem::path Saved;
		const RunResult Recorded{ RunRealLevel(0, true, Saved) };
		InContext.Expect(Recorded.bRan && !Saved.empty() && std::filesystem::exists(Saved), "saved without being asked");
		InContext.Expect(!Recorded.Recording.Preconditions.LevelData.empty() && !Recorded.Recording.Preconditions.Difficulty.empty(), "with its preconditions");

		ReplayRequest Playback;
		Playback.Playback = ReplaySession::Load(Saved);
		if (Playback.Playback.Has())
		{
			ReplaySession::SetRequest(Playback);
			std::filesystem::path Unused;
			const RunResult Played{ RunRealLevel(1, false, Unused) };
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
			const std::string Stored{ LevelLoader::ToJson(Original) };
			InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Stored, "replay_level") && LevelLoader::Load("replay_level", Restored), "reads back");
			InContext.Expect(LevelLoader::ToJson(Restored) == Stored, "and is the same level");
		} });

	InSuite.Add("Replay: a level played back without the bot ends in the same state", [](TestContext& InContext)
		{
		auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
		const auto Saved{ CurrentProfile.Upgrades };
		CurrentProfile.Upgrades["slow_motion"] = 1;
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(1), Level), "level 2 loads");

		const bool bWasHeadless{ view::cocos::AreVisualsHeadless() };
		view::cocos::SetHeadlessVisuals(true);
		ReplayRequest Record;
		Record.bRecord = true;
		ReplaySession::SetRequest(Record);
		const RunResult Recorded{ RunLevel(Level, true, 1.0f / 90.0f, true) };

		const std::filesystem::path File{ std::filesystem::temp_directory_path() / "tanks_unit_test.replay" };
		InContext.Expect(ReplaySession::Save(Recorded.Recording, File), "the recording is saved");
		ReplayRequest Playback;
		Playback.Playback = ReplaySession::Load(File);
		InContext.Expect(Playback.Playback.Has(), "and loaded");
		ReplaySession::SetRequest(Playback);
		// Other frame lengths than recorded, as at another playback speed.
		const RunResult Played{ RunLevel(Level, false, 1.0f / 200.0f) };
		ReplaySession::SetRequest(ReplayRequest());
		view::cocos::SetHeadlessVisuals(bWasHeadless);
		std::filesystem::remove(File);

		InContext.Expect(Recorded.bRan && Played.bRan, "both runs happened");
		InContext.Expect(!Recorded.Recording.Commands.Steps.IsEmpty(), "the bot's commands were recorded");
		InContext.Expect(Recorded.Recording.Commands.Steps.Size() < Steps, "only commands that did something are kept");
		InContext.Expect(Recorded.Recording.Checks.Size() >= 5, "the state was noted regularly");
		bool bSlowed{ false };
		for (const model::ScriptStep& Step : Recorded.Recording.Commands.Steps)
		{
			bSlowed = bSlowed || Step.Command == ECommandType::SlowMotion;
		}
		InContext.Expect(bSlowed, "slow motion was recorded");
		InContext.ExpectEqual(Played.Mismatch, 0u, "no step differs"); 
		CurrentProfile.Upgrades = Saved; });
}
} // namespace game::tests
