#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/ReplayLevelHeadlessTests.h"

#include <filesystem>
#include <system_error>

#include "core/GameContext.h"
#include "core/GameConstants.h"
#include "game/EventReport.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/level/LevelLoader.h"
#include "ports/IInputSource.h"
#include "game/level/LevelRunner.h"
#include "services/InputManager.h"
#include "game/objects/Vehicle.h"
#include "game/replay/ReplaySession.h"
#include "model/replay/Replay.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/HeadlessWorld.h"

namespace game::tests
{
void AddReplayLevelHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("InputManager: the secondary keyboard half is blocked in menus but controls gameplay", [](TestContext& InContext)
		{
		struct FakeSource : ports::IInputSource
		{
			ButtonHandler Handler;
			void SetButtonHandler(const ButtonHandler& InHandler) override { Handler = InHandler; }
		};
		FakeSource Source;
		InputManager& Input{ GameContext::Get<InputManager>() };
		Input.SetSolo();
		GameContext::Get().SetInputSource(&Source);
		Input.AttachSource();

		TArray<model::InputEvent> Events;
		const InputManager::ListenerId Listener = Input.AddListener([&Events](const model::InputEvent& InEvent)
			{ Events.PushBack(InEvent); });
		const auto SendKey = [&Source](const model::Key InKey, const bool bInPressed)
		{
			model::ButtonEvent Event;
			Event.Button = model::InputButton::FromKey(InKey);
			Event.bPressed = bInPressed;
			Source.Handler(Event);
		};

		SendKey(model::Key::Up, true);
		SendKey(model::Key::Up, false);
		Input.StartJoin();
		SendKey(model::Key::W, true);
		SendKey(model::Key::W, false);
		InContext.Expect(Input.IsSlotTaken(1), "the WASD half joined while the arrows half was in the menu");

		Events.Clear();
		SendKey(model::Key::Escape, true);
		InContext.Expect(Events.IsEmpty(), "the secondary player's pause key cannot operate the menu");
		SendKey(model::Key::Escape, false);

		const auto Gameplay{ Input.PushContext(model::InputContext::Gameplay) };
		Events.Clear();
		SendKey(model::Key::W, true);
		SendKey(model::Key::Escape, true);
		InContext.Expect(Events.Size() == 2 && Events[0].Action == model::InputAction::MoveUp && Events[0].Slot == 1
				&& Events[1].Action == model::InputAction::Pause && Events[1].Slot == 1,
			"the secondary player still controls gameplay and can pause");
		SendKey(model::Key::Escape, false);
		SendKey(model::Key::W, false);
		Input.RemoveContext(Gameplay);

		Input.RemoveListener(Listener);
		Input.SetSolo();
		GameContext::Get().SetInputSource(nullptr);
		Input.AttachSource(); });

	InSuite.Add("LevelRunner recording: a run closed before its end is saved in the folder, with its level, and reads back", [](TestContext& InContext)
		{
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), Level), "loads");
		const std::filesystem::path Folder{ std::filesystem::temp_directory_path() / "tanks_runner_replays" };
		std::error_code Error;
		std::filesystem::remove_all(Folder, Error);
		HeadlessWorld World;
		std::filesystem::path Saved;
		{
			LevelRunner Runner;
			Runner.SetLevelIndex(0);
			Runner.StartRecording(0, Folder);
			const ResourceManifest Manifest;
			const bool bStarted{ Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), World.GetLayer(), true) };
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
		const TOptional<model::Replay> Loaded{ ReplaySession::Load(Saved) };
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
			const bool bStarted{ Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), World.GetLayer(), true) };
			InContext.Expect(bStarted, "starts");
			InContext.Expect(bStarted && Runner.GetPlayer() != nullptr, "the player's tank stands");
			const float Seconds{ bStarted ? Runner.RunUntilFinished(1.0f / 30.0f, 60.0f) : 0.0f };
			InContext.Expect(Seconds > 1.0f, "time passes");
			InContext.Expect(Runner.GetSession().Kills > 0 || Runner.IsFinished(), "enemies fall or the level ends");
			// Leave nothing of this run behind for the tests after it.
			HeadlessWorld::DestroyAll();
		} });
	InSuite.Add("LevelRunner: an ally pickup call puts one AI ally of the player's team beside the player, and a second call adds no more", [](TestContext& InContext)
		{
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(4), Level), "level 5 loads");
		HeadlessWorld World;
		{
			LevelRunner Runner;
			const ResourceManifest Manifest;
			const bool bStarted{ Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), World.GetLayer(), false) };
			InContext.Expect(bStarted, "starts");
			const auto CountAllies = []()
			{
				int Count = 0;
				GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&Count](Vehicle& InTank)
					{
						Count += InTank.GetTeam() == ETeam::Player && InTank.GetName() == AllyName.View() && !InTank.IsDestroying() ? 1 : 0; });
				return Count;
			};
			InContext.ExpectEqual(CountAllies(), 0, "no ally before the pickup");
			events::Report("ally.called");
			Runner.Step(1.0f / 30.0f);
			InContext.ExpectEqual(CountAllies(), 1, "the call brings the ally");
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&InContext](Vehicle& InTank)
				{
					if (InTank.GetName() == AllyName.View())
					{
						InContext.Expect(!InTank.IsLeftByPlayer(), "an ally run by a bot is nobody's left tank: its kills and pickups pay");
					} });
			events::Report("ally.called");
			Runner.Step(1.0f / 30.0f);
			InContext.ExpectEqual(CountAllies(), 1, "a second call adds no second ally");
			HeadlessWorld::DestroyAll();
		}
		// A call made in the level before is not the next level's.
		{
			LevelRunner Next;
			const ResourceManifest Manifest;
			const bool bStarted{ Next.Start(Level, Manifest.GetTilesetName(Level.Tileset), World.GetLayer(), false) };
			InContext.Expect(bStarted, "the next level starts");
			Next.Step(1.0f / 30.0f);
			int Count{ 0 };
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&Count](Vehicle& InTank)
				{ Count += InTank.GetName() == AllyName.View() ? 1 : 0; });
			InContext.ExpectEqual(Count, 0, "an old call does not bring an ally into the next level");
			HeadlessWorld::DestroyAll();
		} });

	InSuite.Add("Replay check: the seat totals change the state hash by score and kills, not by coins", [](TestContext& InContext)
		{
			model::GameSession Session;
			const std::uint64_t Plain{ LevelRunner::ComputeStateHash(&Session) };
			Session.Seats[1].Coins = 50;
			InContext.Expect(LevelRunner::ComputeStateHash(&Session) == Plain, "coins are not checked");
			Session.Seats[1].Kills = 1;
			const std::uint64_t Killed{ LevelRunner::ComputeStateHash(&Session) };
			InContext.Expect(Killed != Plain, "a seat's kill is");
			Session.Seats[1].Score = 100;
			InContext.Expect(LevelRunner::ComputeStateHash(&Session) != Killed, "and its score"); });

	InSuite.Add("LevelRunner: in co-op the level is lost only when the last human dies", [](TestContext& InContext)
		{
		struct FakeSource : ports::IInputSource
		{
			ButtonHandler Handler;
			void SetButtonHandler(const ButtonHandler& InHandler) override { Handler = InHandler; }
		};
		FakeSource Source;
		GameContext::Get<InputManager>().SetSolo();
		GameContext::Get().SetInputSource(&Source);
		GameContext::Get<InputManager>().AttachSource();
		for (const bool bDown : { true, false })
		{
			// The main player is on the keyboard, whatever the tests before pressed last.
			model::ButtonEvent Key;
			Key.Button = model::InputButton::FromKey(model::Key::W);
			Key.bPressed = bDown;
			Source.Handler(Key);
		}
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), Level), "level 1 loads");
		HeadlessWorld World;
		{
			LevelRunner Runner;
			const ResourceManifest Manifest;
			InContext.Expect(Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), World.GetLayer(), false), "starts");
			GameContext::Get<InputManager>().StartJoin();
			model::ButtonEvent Press;
			Press.Button = model::InputButton::FromPad(model::PadButton::A, 2);
			Press.bPressed = true;
			Source.Handler(Press);
			Runner.Step(1.0f / 30.0f);
			Vehicle* const First = GameContext::GetPlayer(0);
			Vehicle* const Second = GameContext::GetPlayer(1);
			InContext.Expect(First && Second, "two tanks");
			if (First && Second)
			{
				First->ApplyDamage(100000, ETeam::Enemy);
				Runner.Step(1.0f / 30.0f);
				InContext.Expect(!Runner.IsFinished(), "player 2 plays on");
				Second->ApplyDamage(100000, ETeam::Enemy);
				Runner.Step(1.0f / 30.0f);
				InContext.Expect(Runner.IsFinished(), "nobody is left");
			}
			HeadlessWorld::DestroyAll();
		}
		GameContext::Get<InputManager>().SetSolo(); });

	InSuite.Add("LevelRunner: a second device joining makes a second human tank, and leaving hands it to the AI", [](TestContext& InContext)
		{
		struct FakeSource : ports::IInputSource
		{
			ButtonHandler Handler;
			void SetButtonHandler(const ButtonHandler& InHandler) override { Handler = InHandler; }
		};
		FakeSource Source;
		GameContext::Get<InputManager>().SetSolo();
		GameContext::Get().SetInputSource(&Source);
		GameContext::Get<InputManager>().AttachSource();
		for (const bool bDown : { true, false })
		{
			// The main player is on the keyboard, whatever the tests before pressed last.
			model::ButtonEvent Key;
			Key.Button = model::InputButton::FromKey(model::Key::W);
			Key.bPressed = bDown;
			Source.Handler(Key);
		}
		LevelData Level;
		InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), Level), "level 1 loads");
		HeadlessWorld World;
		{
			LevelRunner Runner;
			const ResourceManifest Manifest;
			InContext.Expect(Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), World.GetLayer(), false), "starts");
			Runner.Step(1.0f / 30.0f);
			InContext.Expect(GameContext::GetPlayer(1) == nullptr, "alone: no second tank");

			GameContext::Get<InputManager>().StartJoin();
			model::ButtonEvent Press;
			Press.Button = model::InputButton::FromPad(model::PadButton::A, 2);
			Press.bPressed = true;
			Source.Handler(Press);
			Runner.Step(1.0f / 30.0f);
			Vehicle* const Second = GameContext::GetPlayer(1);
			InContext.Expect(Second != nullptr && Second->GetTeam() == ETeam::Player, "a second tank of the players' team stands beside the first");
			InContext.Expect(Second != nullptr && !Second->IsBotDriven(), "and a human drives it");
			InContext.ExpectEqual(GameContext::GetPlayers().Size(), std::size_t(2), "two players");
			InContext.Expect(GameContext::Get<InputManager>().GetLastDevice(1) == model::InputDevice::Gamepad, "player 2's hints are for the pad they joined with");
			InContext.Expect(GameContext::Get<InputManager>().GetLastDevice(0) == model::InputDevice::Keyboard, "player 1's hints stay on the keyboard");
			InContext.Expect(GameContext::Get<InputManager>().GetButtonLabel(model::InputContext::Gameplay, model::InputAction::Fire, 1) != GameContext::Get<InputManager>().GetButtonLabel(model::InputContext::Gameplay, model::InputAction::Fire, 0), "each player's fire key is shown for their own device");

			GameContext::Get<InputManager>().UnbindSlot(1);
			Runner.Step(1.0f / 30.0f);
			Vehicle* const Left = GameContext::GetPlayer(1);
			InContext.Expect(Left != nullptr && Left->IsBotDriven(), "a player who leaves hands the tank to the AI");
			InContext.Expect(Left != nullptr && Left->IsLeftByPlayer(), "and the tank is marked as left");

			Vehicle* Enemies[2] = {};
			for (int Frame = 0; Frame < 600 && !Enemies[1]; ++Frame)
			{
				Runner.Step(1.0f / 30.0f);
				std::size_t Found{ 0 };
				GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
					{
						if (Found < 2 && InTank.GetTeam() == ETeam::Enemy && !InTank.IsDestroying())
						{
							Enemies[Found++] = &InTank;
						} });
			}
			InContext.Expect(Enemies[1] != nullptr, "two enemies came");
			if (Enemies[1])
			{
				const int Coins{ Runner.GetSession().Coins };
				Enemies[0]->ApplyDamage(100000, { ETeam::Player, true });
				InContext.ExpectEqual(Runner.GetSession().Coins, Coins, "a kill by the left player's tank pays nothing");
				Enemies[1]->ApplyDamage(100000, { ETeam::Player, false, 1 });
				InContext.Expect(Runner.GetSession().Coins > Coins, "a player's kill pays");
				const model::SeatTotals& Guest{ Runner.GetSession().Seats[1] };
				InContext.Expect(Guest.Kills == 1 && Guest.Score > 0 && Guest.Coins == Runner.GetSession().Coins - Coins, "a seat's kill is counted for that seat");
				InContext.ExpectEqual(Runner.GetSession().Seats[0].Kills, 0, "and for no other");
			}
			if (Left)
			{
				Left->ApplyDamage(100000, ETeam::Enemy);
			}
			for (int Frame = 0; Frame < 90; ++Frame)
			{
				Runner.Step(1.0f / 30.0f);
			}
			GameContext::Get<InputManager>().StartJoin();
			Source.Handler(Press);
			Runner.Step(1.0f / 30.0f);
			InContext.Expect(GameContext::Get<InputManager>().IsSlotTaken(1) && GameContext::GetPlayer(1) == nullptr, "a seat whose tank died gets no new one in this level");
			HeadlessWorld::DestroyAll();
		}
		GameContext::Get<InputManager>().SetSolo();
		GameContext::Get().SetInputSource(nullptr);
		GameContext::Get<InputManager>().AttachSource(); });
}
} // namespace game::tests
