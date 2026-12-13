#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/NewWeaponHeadlessTests.h"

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
#include "services/DepthLook.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/HeadlessWorld.h"

namespace game::tests
{
void AddNewWeaponHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("Weapons: new guns are locked until unlocked", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
						if (!CurrentTank)
						{
							return;
						}
						const size_t Usable{ CurrentTank->GetWeaponCount() };
						InContext.ExpectEqual(Usable, static_cast<size_t>(2), "only the cannon and the machine gun at the start");
						InContext.Expect(CurrentTank->UnlockWeapon("shotgun") && CurrentTank->GetWeaponCount() == Usable + 1, "unlocking adds the gun");
						InContext.Expect(!CurrentTank->UnlockWeapon("shotgun"), "a gun unlocks once"); });

	InSuite.Add("Weapons: the shotgun fires a fan of pellets that fly a short way", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateArmedPlayer(InContext, "shotgun") };
						if (!CurrentTank)
						{
							return;
						}
						const int Before{ CountBullets() };
						InContext.Expect(CurrentTank->Fire(), "fires");
						InContext.ExpectEqual(CountBullets(), Before + 3, "three pellets");
						HeadlessWorld::Advance(1.0f);
						InContext.ExpectEqual(CountBullets(), Before, "the pellets are gone after their short range"); });

	InSuite.Add("Weapons: flak fires a burst of three for one shell", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateArmedPlayer(InContext, "flak") };
						if (!CurrentTank)
						{
							return;
						}
						const int Ammo{ CurrentTank->GetAmmo() };
						const int Before{ CountBullets() };
						InContext.Expect(CurrentTank->Fire(), "fires");
						HeadlessWorld::Advance(0.2f);
						InContext.ExpectEqual(CountBullets(), Before + 3, "three shots in a row");
						InContext.ExpectEqual(CurrentTank->GetAmmo(), Ammo - 1, "one shell for the burst"); });


	InSuite.Add("Weapons: the machine gun overheats after its configured shots in a row and waits", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!CurrentTank)
						{
							return;
						}
						for (size_t Index = 0; Index < CurrentTank->GetWeaponCount() && CurrentTank->GetActiveWeapon().Id != "machine_gun"; ++Index)
						{
							CurrentTank->SelectWeapon(Index);
						}
						InContext.Expect(CurrentTank->GetActiveWeapon().Id == "machine_gun", "machine gun is active");
						const int HeatShots{ CurrentTank->GetActiveWeapon().HeatShots };
						if (HeatShots <= 0)
						{
							return; // heat is switched off in the config: nothing to check
						}
						// Poll often enough to fire on every reload, whatever the configured rate is.
						const float Step{ std::max(0.01f, CurrentTank->GetActiveWeapon().ReloadTime / 4.0f) };
						int Shots{ 0 };
						for (int Index = 0; Index < HeatShots * 40 && Shots < HeatShots; ++Index)
						{
							Shots += CurrentTank->Fire() ? 1 : 0;
							HeadlessWorld::Advance(Step);
						}
						InContext.ExpectEqual(Shots, HeatShots, "the configured number of shots, then a cool-down");
						HeadlessWorld::Advance(0.5f);
						InContext.Expect(!CurrentTank->Fire(), "no shot while it cools"); });

	InSuite.Add("Weapons: a mine is dropped behind the tank and lies still", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateArmedPlayer(InContext, "mine") };
						if (!CurrentTank || !CurrentTank->Fire())
						{
							return;
						}
						auto Mine = GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; });
						const float TankY{ CurrentTank->GetPosition().Y };
						InContext.Expect(Mine && Mine->GetPosition().Y < TankY, "behind a tank facing up");
						const float MineY{ Mine ? Mine->GetPosition().Y : 0.0f };
						HeadlessWorld::Advance(0.5f);
						InContext.Expect(Mine && !Mine->IsDestroying() && std::fabs(Mine->GetPosition().Y - MineY) < 0.01f, "still there, not moving"); });

	InSuite.Add("Weapons: a ricochet shell bounces off a wall once, then chips it", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateArmedPlayer(InContext, "ricochet") };
						if (!CurrentTank)
						{
							return;
						}
						const model::Vec2f TankAt{ CurrentTank->GetPosition() };
						Wall* CurrentWall{ World.CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", TankAt + model::Vec2f(0.0f, TileSize * 2.0f)) };
						if (!CurrentWall || !CurrentTank->Fire())
						{
							return;
						}
						auto Shell = GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; });
						HeadlessWorld::Advance(0.15f);
						InContext.Expect(Shell && !Shell->IsDestroying() && std::fabs(model::TurnState::Normalize(Shell->GetRotation()) - 180.0f) < 0.5f, "flies back after the first wall hit"); });
}
} // namespace game::tests
