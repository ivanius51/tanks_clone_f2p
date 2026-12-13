#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/MovementTankHeadlessTests.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "ports/ILogSink.h"
#include "core/ConfigReader.h"
#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/JsonConfigNode.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TFunctionRef.h"
#include "templates/TManagerSet.h"
#include "templates/TObjectPool.h"
#include "templates/TRingBuffer.h"
#include "templates/TSlotMap.h"
#include "templates/TStoredString.h"
#include "templates/TUniquePtr.h"
#include "templates/TTemplateHelper.h"
#include "core/ObjectCast.h"
#include "core/ResourceIds.h"
#include "templates/TTypeList.h"
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettings.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/components/Ability.h"
#include "game/components/Buff.h"
#include "game/components/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/EnemyCatalogLoader.h"
#include "game/level/EnemySpawner.h"
#include "game/level/LevelDataLoader.h"
#include "game/level/LevelLoader.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/TankLoader.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/control/PlayerControls.h"
#include "model/input/InputBindings.h"
#include "model/ai/CloakCycle.h"
#include "model/progression/CampaignList.h"
#include "model/editor/CustomLibrary.h"
#include "model/render/DepthLookSettings.h"
#include "model/editor/LightControlRules.h"
#include "model/editor/LightEditorSpawns.h"
#include "model/editor/LitClassesWriter.h"
#include "services/DepthLook.h"
#include "model/render/PointLights.h"
#include "model/render/GraphicsQuality.h"
#include "model/physics/GridPath.h"
#include "model/render/Animation.h"
#include "model/render/BarMeter.h"
#include "model/progression/HoverBook.h"
#include "model/render/MapCamera.h"
#include "model/render/VisibilityMap.h"
#include "model/render/RichText.h"
#include "model/render/MusicDirector.h"
#include "model/render/ScriptCamera.h"
#include "model/base/ScriptPlayer.h"
#include "model/combat/BulletClash.h"
#include "model/ai/AiFeatureSet.h"
#include "model/ai/AiTactic.h"
#include "model/ai/CampWatch.h"
#include "model/ai/AiTactics.h"
#include "model/base/ConfigCatalog.h"
#include "model/combat/Cooldown.h"
#include "model/combat/Countdown.h"
#include "model/combat/GameEvents.h"
#include "model/combat/LevelOutcome.h"
#include "model/combat/GameObject.h"
#include "model/physics/PhysicsObject.h"
#include "model/base/Scheduler.h"
#include "ports/IObjectVisual.h"
#include "viewmodel/GameObjectState.h"
#include "model/base/TimerManager.h"
#include "templates/TTimeBudget.h"
#include "model/base/SimulationClock.h"
#include "model/combat/DropTimer.h"
#include "model/base/WeightedTable.h"
#include "model/combat/PhaseTracker.h"
#include "model/combat/LobFlight.h"
#include "model/ai/RepairPicker.h"
#include "model/combat/ShotSide.h"
#include "model/input/InputContextStack.h"
#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "services/ProfileSerializer.h"
#include "model/editor/EditorLayout.h"
#include "model/editor/EditorPalette.h"
#include "model/tilemerge/GroundMap.h"
#include "game/control/GameCommand.h"
#include "model/editor/LevelLegend.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"
#include "model/base/JsonValue.h"
#include "model/base/MathTypes.h"
#include "model/base/Random.h"
#include "model/base/NodeNavigator.h"
#include "model/combat/TurnState.h"
#include "model/combat/ArcTurn.h"
#include "model/combat/ChargeState.h"
#include "model/progression/UpgradeTree.h"
#include "model/progression/AchievementBook.h"
#include "model/combat/DeathPenalty.h"
#include "model/progression/DifficultyBook.h"
#include "model/combat/DropRoller.h"
#include "model/base/RefCounted.h"
#include "model/base/ResourceStatus.h"
#include "model/base/ResourceTable.h"
#include "model/render/ScreenLayout.h"
#include "model/render/WidgetLayout.h"
#include "model/render/TextSize.h"
#include "model/physics/CellGrid.h"
#include "model/base/WorkQueue.h"
#include "services/ResourceLoadJob.h"
#include "services/ResourceManager.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "services/UpgradeManager.h"
#include "services/AchievementManager.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/HeadlessWorld.h"

namespace game::tests
{
void AddMovementTankHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("Weapons: a held trigger fires the cannon once, until auto-fire is bought for it", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!CurrentTank || !CurrentTank->SelectWeapon(0))
						{
							return;
						}
						const int StartAmmo{ CurrentTank->GetAmmo() };
						InContext.Expect(!CurrentTank->CanAutoFire(), "the cannon does not auto-fire by default");
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::StartFiring));
						HeadlessWorld::Advance(CurrentTank->GetReloadRemaining() * 3.0f);
						InContext.ExpectEqual(CurrentTank->GetAmmo(), StartAmmo - 1, "one shell for one press");
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::StopFiring));

						InContext.Expect(CurrentTank->EnableAutoFire("cannon") && CurrentTank->CanAutoFire(), "the upgrade turns auto-fire on");
						InContext.Expect(!CurrentTank->EnableAutoFire("no_such_gun"), "an unknown weapon is reported"); });


	InSuite.Add("Weapons: a held trigger keeps an auto-fire gun firing each time it is ready, until released", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->EnableAutoFire("cannon");
						const int StartAmmo{ CurrentTank->GetAmmo() };
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::StartFiring));
						InContext.Expect(CurrentTank->IsTriggerHeld() && CurrentTank->GetAmmo() == StartAmmo - 1, "the first shell leaves at once");

						const float Reload{ CurrentTank->GetReloadRemaining() };
						HeadlessWorld::Advance(Reload * 2.5f);
						InContext.Expect(CurrentTank->GetAmmo() <= StartAmmo - 3, "more shells follow while the trigger is held");

						CurrentTank->OnCommandReceived(GameCommand(ECommandType::StopFiring));
						const int AfterRelease{ CurrentTank->GetAmmo() };
						HeadlessWorld::Advance(Reload * 2.5f);
						InContext.Expect(!CurrentTank->IsTriggerHeld() && CurrentTank->GetAmmo() == AfterRelease, "no more shots after the release"); });

	InSuite.Add("GameEvents: a killed object emits object.killed for its own subject, and listeners can be removed", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Victim{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						Vehicle* Other{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", model::Vec2f(TileSize * 6.5f, TileSize * 4.5f)) };
						if (!Victim || !Other)
						{
							return;
						}
						model::GameEvents& Events{ GameContext::Get<model::GameEvents>() };
						int Mine{ 0 };
						int Any{ 0 };
						const model::GameEvents::ListenerId MineId = Events.Listen("object.killed", [&Mine](const model::GameEvent&) { ++Mine; }, Victim->GetEventSubject());
						const model::GameEvents::ListenerId AnyId = Events.Listen("object.killed", [&Any](const model::GameEvent&) { ++Any; });
						Other->ApplyDamage(100000, ETeam::Player);
						InContext.Expect(Mine == 0 && Any == 1, "another object's death reaches only the open listener");
						Victim->ApplyDamage(100000, ETeam::Player);
						InContext.Expect(Mine == 1 && Any == 2, "its own death reaches both");
						Events.Unlisten(MineId);
						Events.Unlisten(AnyId); });

	InSuite.Add("LevelOutcome: the first ending counts, later ones are ignored", [](TestContext& InContext)
		{
		HeadlessWorld World;
						model::LevelOutcome Outcome;
						InContext.Expect(!Outcome.IsFinished() && Outcome.GetLoseReason() == "RESULT_TANK_LOST", "a new level is running, the default reason is the tank");
						Outcome.SetLoseReason("RESULT_BASE_LOST");
						InContext.Expect(Outcome.Finish(false), "the first ending is taken");
						InContext.Expect(!Outcome.Finish(true), "a second one is not");
						InContext.Expect(Outcome.IsFinished() && !Outcome.WasWon() && Outcome.GetLoseReason() == "RESULT_BASE_LOST", "the level stays lost with its reason");
						InContext.Expect(*Outcome.GetFinishedFlag(), "the shared flag follows"); });

	InSuite.Add("LevelOutcome: the result becomes due once after its delay, or at once when skipped", [](TestContext& InContext)
		{
		HeadlessWorld World;
						model::LevelOutcome Outcome;
						Outcome.Finish(true);
						Outcome.StartResultTimer(1.0f);
						InContext.Expect(!Outcome.UpdateResultTimer(0.4f) && Outcome.IsResultPending(), "not yet");
						InContext.Expect(Outcome.UpdateResultTimer(0.7f) && !Outcome.IsResultPending(), "due after the delay");
						InContext.Expect(!Outcome.UpdateResultTimer(5.0f), "due only once");
						Outcome.StartResultTimer(10.0f);
						InContext.Expect(Outcome.SkipResultTimer() && !Outcome.UpdateResultTimer(20.0f), "skipping takes it out of the timer");
						InContext.Expect(!Outcome.SkipResultTimer(), "nothing left to skip"); });

	InSuite.Add("Movement: a frozen tank (the garage preview) ignores move orders and stands still", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->Control(ECommandType::MoveForward);
						CurrentTank->SetFrozen(true);
						CurrentTank->Control(ECommandType::MoveLeft);
						const model::Vec2f Start{ CurrentTank->GetPosition() };
						HeadlessWorld::Advance(0.5f);
						const model::Vec2f End{ CurrentTank->GetPosition() };
						InContext.Expect(std::fabs(End.X - Start.X) < 0.01f && std::fabs(End.Y - Start.Y) < 0.01f, "it did not move"); });

	InSuite.Add("Movement: two tanks stuck inside each other can drive apart, but not deeper in", [](TestContext& InContext)
		{
		HeadlessWorld World;
						const model::Vec2f Center(TileSize * 4.5f, TileSize * 4.5f);
						Vehicle* First{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), Center) };
						Vehicle* Second{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", Center + model::Vec2f(10.0f, 0.0f)) };
						if (!First || !Second)
						{
							return;
						}
						InContext.Expect(OverlapArea(*First, *Second) > 0.0f, "they overlap at the start");
						InContext.Expect(First->CanMoveTo((Center - model::Vec2f(8.0f, 0.0f))), "a step away from the other tank is allowed");
						InContext.Expect(!First->CanMoveTo((Center + model::Vec2f(8.0f, 0.0f))), "a step deeper into it is not");

						Vehicle* Third{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", Center - model::Vec2f(TileSize, 0.0f)) };
						InContext.Expect(Third && !Third->CanMoveTo((Center - model::Vec2f(TileSize - 24.0f, 0.0f))), "a free tank still cannot drive into another"); });

	InSuite.Add("Movement: tanks inside each other separate by themselves, but not into a wall", [](TestContext& InContext)
		{
		HeadlessWorld World;
						const model::Vec2f Center(TileSize * 4.5f, TileSize * 4.5f);
						Vehicle* First{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), Center) };
						Vehicle* Second{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), Center) };
						Wall* CurrentWall{ World.CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", Center + model::Vec2f(TileSize, 0.0f)) };
						if (!First || !Second || !CurrentWall)
						{
							return;
						}
						InContext.Expect(OverlapArea(*First, *Second) > 0.0f, "they start on the same spot");
						HeadlessWorld::Advance(1.0f);
						const float Share{ GameContext::Get<ConfigReader>().GetConfig(HeadlessWorld::PlayerTankPath()).GetValueOr("body_radius_share", 0.0f) };
						const float Width{ std::min(First->GetCollisionRect().Size.X, First->GetCollisionRect().Size.Y) };
						InContext.Expect(Share > 0.0f && std::fabs(Width - 0.75f * TileSize * Share) < 0.01f, "the body has the size from the config");
						InContext.Expect(First->GetPosition().DistanceTo(Second->GetPosition()) >= Width - 0.01f, "their round bodies no longer overlap");
						InContext.Expect(!CurrentWall->Blocks(First->GetCollisionRect()) && !CurrentWall->Blocks(Second->GetCollisionRect()), "none was pushed into the wall"); });

	InSuite.Add("Movement: turning never moves the tank sideways, not even towards the grid", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f + 20.0f, TileSize * 4.5f)) };
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						HeadlessWorld::Advance(0.3f);
						const float StartX{ CurrentTank->GetPosition().X };

						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveForward));
						HeadlessWorld::Advance(1.0f);
						InContext.ExpectNear(CurrentTank->GetPosition().X, StartX, 0.01f, "the same column after the turn and a second of driving");
						InContext.Expect(CurrentTank->GetPosition().Y > TileSize * 5.5f, "it drove ahead");
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::Stop)); });

	// Stone at columns 3 and 5 of row 6 leaves a one-tile gap at column 4; the tank comes from below.
	auto GapTest = [](TestContext& InContext, HeadlessWorld& World, const float InOffset) -> float
	{
		World.CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", model::Vec2f(TileSize * 3.5f, TileSize * 6.5f));
		World.CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", model::Vec2f(TileSize * 5.5f, TileSize * 6.5f));
		Vehicle* CurrentTank{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f + InOffset, TileSize * 4.5f)) };
		if (!CurrentTank)
		{
			return 0.0f;
		}
		CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveForward));
		HeadlessWorld::Advance(1.5f);
		CurrentTank->OnCommandReceived(GameCommand(ECommandType::Stop));
		return CurrentTank->GetPosition().Y;
	};

	InSuite.Add("Movement: a tank catching the corner of a gap slides into it", [GapTest](TestContext& InContext)
		{
		HeadlessWorld World;
						const float Y{ GapTest(InContext, World, 14.0f) };
						InContext.Expect(Y > TileSize * 7.5f, "it got through the one-tile gap (y " + std::to_string(static_cast<int>(Y)) + ")"); });

	InSuite.Add("Movement: a tank mostly against a wall (its round side past the corner) does not slide, it stops", [GapTest](TestContext& InContext)
		{
		HeadlessWorld World;
						const float Y{ GapTest(InContext, World, 52.0f) };
						InContext.Expect(Y < TileSize * 6.0f, "it stopped below the wall (y " + std::to_string(static_cast<int>(Y)) + ")"); });

	InSuite.Add("Spawning: an enemy never appears inside another one", [](TestContext& InContext)
		{
		HeadlessWorld World;
						LevelData CurrentLevel{ LevelLoader::CreateEmpty() };
						CurrentLevel.Rows[GridRows - 1][0] = tiles::PlayerSpawn;
						CurrentLevel.Rows[0][0] = tiles::EnemySpawn;
						CurrentLevel.EnemyIds = { FPersistentString{ "Heavy" } };
						Wave CurrentWave;
						CurrentWave.Delay = 0.0f;
						CurrentWave.Interval = 0.0f;
						CurrentWave.MaxAlive = 3;
						CurrentWave.Entries.PushBack({ tiles::EnemySpawn, 3 });
						CurrentLevel.Waves.PushBack(CurrentWave);

						const model::Vec2f Point(TileSize / 2, (GridRows - 0.5f) * TileSize);
						EnemySpawner CurrentSpawner(World.GetLayer(), model::RectF(0, 0, GridColumns * TileSize, GridRows * TileSize), CurrentLevel, { { tiles::EnemySpawn,{ Point } } });
						TArray<Vehicle*> CurrentEnemies;
						CurrentSpawner.OnSpawned = [&CurrentEnemies](Vehicle& InTank) { CurrentEnemies.PushBack(&InTank); };
						for (int CurrentFrame = 0; CurrentFrame < 60; ++CurrentFrame)
						{
							CurrentSpawner.Update(FrameTime);
							HeadlessWorld::Advance(FrameTime);
						}

						for (size_t Index = 0; Index < CurrentEnemies.Size(); ++Index)
						{
							for (size_t InnerIndex = Index + 1; InnerIndex < CurrentEnemies.Size(); ++InnerIndex)
							{
								InContext.Expect(OverlapArea(*CurrentEnemies[Index], *CurrentEnemies[InnerIndex]) <= 0.0f, "enemies " + std::to_string(Index) + " and " + std::to_string(InnerIndex) + " do not overlap");
							}
						}
						InContext.Expect(!CurrentEnemies.IsEmpty(), "an enemy appeared");
						InContext.Note(std::to_string(CurrentEnemies.Size()) + " enemies appeared in one second from one point"); });
}
} // namespace game::tests
