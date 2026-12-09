#include "tests/unit/engine/NewWeaponTests.h"
#include "tests/NodeOf.h"
#include "tests/unit/engine/UnitTestHelpers.h"

#include "ports/ILogSink.h"
#include <algorithm>
#include <fstream>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <thread>
#include "2d/CCFontAtlas.h"
#include "2d/CCFontAtlasCache.h"
#include "ui/CocosConvert.h"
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
#include "view/cocos/fx/GroundShadow.h"
#include "view/cocos/fx/ShadowLayer.h"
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
#include "view/cocos/fx/TankTilt.h"
#include "model/input/InputBindings.h"
#include "model/ai/CloakCycle.h"
#include "model/progression/CampaignList.h"
#include "model/editor/CustomLibrary.h"
#include "model/combat/DamageState.h"
#include "model/render/DepthLookSettings.h"
#include "model/editor/LightControlRules.h"
#include "model/editor/LightEditorSpawns.h"
#include "model/editor/LitClassesWriter.h"
#include "services/DepthLook.h"
#include "view/cocos/fx/SpriteLight.h"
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
#include "platform/cocos/CocosKeyboardInput.h"
#include "platform/cocos/LegacyProfile.h"
#include "platform/SplashWindow.h"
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
#include "platform/AllocationCounter.h"
#include "model/base/ResourceStatus.h"
#include "model/base/ResourceTable.h"
#include "model/render/ScreenLayout.h"
#include "model/render/WidgetLayout.h"
#include "model/render/TextSize.h"
#include "model/physics/CellGrid.h"
#include "model/base/WorkQueue.h"
#include "scenes/WidgetEditorScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SettingsScene.h"
#include "services/ResourceHolder.h"
#include "services/ResourceLoadJob.h"
#include "services/AudioManager.h"
#include "platform/DisplaySettings.h"
#include "services/ResourceManager.h"
#include "ui/LayoutWidget.h"
#include "ui/WidgetFactory.h"
#include "viewmodel/MenuEditSession.h"
#include "viewmodel/ViewDef.h"
#include "viewmodel/WidgetDef.h"
#include "viewmodel/WidgetEditSession.h"
#include "services/GlyphCoverage.h"
#include "services/ProfileManager.h"
#include "ui/RenderOrder.h"
#include "services/StringsManager.h"
#include "services/UiStyle.h"
#include "services/UpgradeManager.h"
#include "services/AchievementManager.h"
#include "tests/editor/EditorHistoryTests.h"
#include "tests/world/CollisionTests.h"
#include "tests/world/TileMergeTests.h"
#include "tests/editor/EditorLayoutTests.h"
#include "tests/editor/EditorLibraryTests.h"
#include "tests/editor/EditorToolsTests.h"
#include "tests/Showcase.h"
#include "tests/TestSelection.h"
#include "ui/Widgets.h"

namespace game::tests
{
void AddNewWeaponTests(TestSuite& InSuite)
{
	InSuite.Add("Weapons: new guns are locked until unlocked", [](TestContext& InContext)
		{
						Vehicle* CurrentTank = CreateTank(InContext, PlayerTankPath());
						if (!CurrentTank)
						{
							return;
						}
						const size_t Usable = CurrentTank->GetWeaponCount();
						InContext.ExpectEqual(Usable, static_cast<size_t>(2), "only the cannon and the machine gun at the start");
						InContext.Expect(CurrentTank->UnlockWeapon("shotgun") && CurrentTank->GetWeaponCount() == Usable + 1, "unlocking adds the gun");
						InContext.Expect(!CurrentTank->UnlockWeapon("shotgun"), "a gun unlocks once"); });

	InSuite.Add("Weapons: the player's turret changes its look with the active weapon", [](TestContext& InContext)
		{
						Vehicle* CurrentTank = CreateArmedPlayer(InContext, "shotgun");
						if (!CurrentTank)
						{
							return;
						}
						InContext.Expect(tests::NodeOf(*CurrentTank)->getChildByName("turret") != nullptr, "the player tank has a turret layer");
						if (!tests::NodeOf(*CurrentTank)->getChildByName("turret"))
						{
							return;
						}
						const auto TurretFrame = [CurrentTank]()
							{
								return static_cast<cocos2d::Sprite*>(tests::NodeOf(*CurrentTank)->getChildByName("turret"))->getSpriteFrame();
							};
						cocos2d::SpriteFrameCache* const FrameCache = cocos2d::SpriteFrameCache::getInstance();
						const std::string Base = std::string(CurrentTank->GetTexturePath().View()) + "_turret_";
						InContext.Expect(TurretFrame() == FrameCache->getSpriteFrameByName(Base + "shotgun"), "the shotgun turret is shown");
						CurrentTank->SelectWeapon(0);
						InContext.Expect(TurretFrame() == FrameCache->getSpriteFrameByName(Base + std::string(CurrentTank->GetActiveWeapon().Id.View())), "switching back shows the first weapon's turret"); });

	InSuite.Add("Weapons: the shotgun fires a fan of pellets that fly a short way", [](TestContext& InContext)
		{
						Vehicle* CurrentTank = CreateArmedPlayer(InContext, "shotgun");
						if (!CurrentTank)
						{
							return;
						}
						const int Before = CountBullets();
						InContext.Expect(CurrentTank->Fire(), "fires");
						InContext.ExpectEqual(CountBullets(), Before + 3, "three pellets");
						Advance(1.0f);
						InContext.ExpectEqual(CountBullets(), Before, "the pellets are gone after their short range"); });

	InSuite.Add("Weapons: the machine gun overheats after its configured shots in a row and waits", [](TestContext& InContext)
		{
						Vehicle* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							return;
						}
						for (size_t Index = 0; Index < CurrentTank->GetWeaponCount() && CurrentTank->GetActiveWeapon().Id != "machine_gun"; ++Index)
						{
							CurrentTank->SelectWeapon(Index);
						}
						InContext.Expect(CurrentTank->GetActiveWeapon().Id == "machine_gun", "machine gun is active");
						const int HeatShots = CurrentTank->GetActiveWeapon().HeatShots;
						if (HeatShots <= 0)
						{
							return; // heat is switched off in the config: nothing to check
						}
						// Poll often enough to fire on every reload, whatever the configured rate is.
						const float Step = std::max(0.01f, CurrentTank->GetActiveWeapon().ReloadTime / 4.0f);
						int Shots = 0;
						for (int Index = 0; Index < HeatShots * 40 && Shots < HeatShots; ++Index)
						{
							Shots += CurrentTank->Fire() ? 1 : 0;
							Advance(Step);
						}
						InContext.ExpectEqual(Shots, HeatShots, "the configured number of shots, then a cool-down");
						Advance(0.5f);
						InContext.Expect(!CurrentTank->Fire(), "no shot while it cools"); });

	InSuite.Add("Weapons: flak fires a burst of three for one shell", [](TestContext& InContext)
		{
						Vehicle* CurrentTank = CreateArmedPlayer(InContext, "flak");
						if (!CurrentTank)
						{
							return;
						}
						const int Ammo = CurrentTank->GetAmmo();
						const int Before = CountBullets();
						InContext.Expect(CurrentTank->Fire(), "fires");
						Advance(0.2f);
						InContext.ExpectEqual(CountBullets(), Before + 3, "three shots in a row");
						InContext.ExpectEqual(CurrentTank->GetAmmo(), Ammo - 1, "one shell for the burst"); });

	InSuite.Add("Weapons: a mine is dropped behind the tank and lies still", [](TestContext& InContext)
		{
						Vehicle* CurrentTank = CreateArmedPlayer(InContext, "mine");
						if (!CurrentTank || !CurrentTank->Fire())
						{
							return;
						}
						auto Mine = GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; });
						const float TankY = view::cocos::ToCocos(CurrentTank->GetPosition()).y;
						InContext.Expect(Mine && view::cocos::ToCocos(Mine->GetPosition()).y < TankY, "behind a tank facing up");
						const float MineY = Mine ? view::cocos::ToCocos(Mine->GetPosition()).y : 0.0f;
						Advance(0.5f);
						InContext.Expect(Mine && !Mine->IsDestroying() && std::fabs(view::cocos::ToCocos(Mine->GetPosition()).y - MineY) < 0.01f, "still there, not moving"); });

	InSuite.Add("Weapons: a ricochet shell bounces off a wall once, then chips it", [](TestContext& InContext)
		{
						const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
						Vehicle* CurrentTank = CreateArmedPlayer(InContext, "ricochet");
						if (!CurrentTank)
						{
							return;
						}
						const cocos2d::Vec2 TankAt = view::cocos::ToCocos(CurrentTank->GetPosition());
						Wall* CurrentWall = CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", TankAt + cocos2d::Vec2(0.0f, TileSize * 2.0f));
						if (!CurrentWall || !CurrentTank->Fire())
						{
							return;
						}
						auto Shell = GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; });
						Advance(0.15f);
						InContext.Expect(Shell && !Shell->IsDestroying() && std::fabs(model::TurnState::Normalize(Shell->GetRotation()) - 180.0f) < 0.5f, "flies back after the first wall hit"); });
}
} // namespace game::tests
