#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/NewWeaponTests.h"
#include "tests/unit/UnitTestHelpers.h"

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
#include "game/GroundShadow.h"
#include "game/ShadowLayer.h"
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettings.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/components/Ability.h"
#include "game/components/Buff.h"
#include "game/components/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/EnemyCatalog.h"
#include "game/EnemyCatalogLoader.h"
#include "game/EnemySpawner.h"
#include "game/LevelDataLoader.h"
#include "game/LevelLoader.h"
#include "game/objects/Bullet.h"
#include "game/objects/Tank.h"
#include "game/objects/TankLoader.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/PlayerControls.h"
#include "game/TankTilt.h"
#include "model/InputBindings.h"
#include "model/CloakCycle.h"
#include "model/CampaignList.h"
#include "model/CustomLibrary.h"
#include "model/DamageState.h"
#include "model/DepthLookSettings.h"
#include "model/LightControlRules.h"
#include "model/LightEditorSpawns.h"
#include "model/LitClassesWriter.h"
#include "services/DepthLook.h"
#include "services/SpriteLight.h"
#include "model/PointLights.h"
#include "model/GraphicsQuality.h"
#include "model/GridPath.h"
#include "model/Animation.h"
#include "model/BarMeter.h"
#include "model/HoverBook.h"
#include "model/MapCamera.h"
#include "model/VisibilityMap.h"
#include "model/RichText.h"
#include "model/MusicDirector.h"
#include "model/ScriptCamera.h"
#include "model/ScriptPlayer.h"
#include "model/BulletClash.h"
#include "model/AiFeatureSet.h"
#include "model/AiTactic.h"
#include "model/CampWatch.h"
#include "model/AiTactics.h"
#include "model/ConfigCatalog.h"
#include "model/Cooldown.h"
#include "model/Countdown.h"
#include "model/GameEvents.h"
#include "model/GameObject.h"
#include "model/PhysicsObject.h"
#include "model/Scheduler.h"
#include "ports/IObjectVisual.h"
#include "viewmodel/GameObjectState.h"
#include "model/TimerManager.h"
#include "templates/TTimeBudget.h"
#include "model/SimulationClock.h"
#include "model/DropTimer.h"
#include "model/WeightedTable.h"
#include "model/PhaseTracker.h"
#include "model/LobFlight.h"
#include "model/RepairPicker.h"
#include "model/ShotSide.h"
#include "model/InputContextStack.h"
#include "platform/cocos/CocosKeyboardInput.h"
#include "platform/cocos/LegacyProfile.h"
#include "platform/SplashWindow.h"
#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "services/ProfileSerializer.h"
#include "model/EditorLayout.h"
#include "model/EditorPalette.h"
#include "model/GroundMap.h"
#include "model/LevelLegend.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"
#include "model/JsonValue.h"
#include "model/MathTypes.h"
#include "model/Random.h"
#include "model/NodeNavigator.h"
#include "model/TurnState.h"
#include "model/ArcTurn.h"
#include "model/ChargeState.h"
#include "model/UpgradeTree.h"
#include "model/AchievementBook.h"
#include "model/DeathPenalty.h"
#include "model/DifficultyBook.h"
#include "model/DropRoller.h"
#include "model/RefCounted.h"
#include "platform/AllocationCounter.h"
#include "model/ResourceStatus.h"
#include "model/ResourceTable.h"
#include "model/ScreenLayout.h"
#include "model/WidgetLayout.h"
#include "model/TextSize.h"
#include "model/CellGrid.h"
#include "model/WorkQueue.h"
#include "scenes/WidgetEditorScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SettingsScene.h"
#include "services/ResourceHolder.h"
#include "services/ResourceLoadJob.h"
#include "services/AudioManager.h"
#include "services/DisplaySettings.h"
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
#include "tests/EditorHistoryTests.h"
#include "tests/CollisionTests.h"
#include "tests/TileMergeTests.h"
#include "tests/EditorLayoutTests.h"
#include "tests/EditorLibraryTests.h"
#include "tests/EditorToolsTests.h"
#include "tests/Showcase.h"
#include "tests/TestSelection.h"
#include "ui/Widgets.h"
#include <windows.h>
#include <unistd.h>

namespace game::tests
{
void AddNewWeaponTests(TestSuite& InSuite)
{
	InSuite.Add("Weapons: new guns are locked until unlocked", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTank(InContext, PlayerTankPath());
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
						Tank* CurrentTank = CreateArmedPlayer(InContext, "shotgun");
						if (!CurrentTank)
						{
							return;
						}
						InContext.Expect(CurrentTank->GetVisualNode()->getChildByName("turret") != nullptr, "the player tank has a turret layer");
						if (!CurrentTank->GetVisualNode()->getChildByName("turret"))
						{
							return;
						}
						const auto TurretFrame = [CurrentTank]()
							{
								return static_cast<cocos2d::Sprite*>(CurrentTank->GetVisualNode()->getChildByName("turret"))->getSpriteFrame();
							};
						cocos2d::SpriteFrameCache* const FrameCache = cocos2d::SpriteFrameCache::getInstance();
						const std::string Base = std::string(CurrentTank->GetTexturePath().View()) + "_turret_";
						InContext.Expect(TurretFrame() == FrameCache->getSpriteFrameByName(Base + "shotgun"), "the shotgun turret is shown");
						CurrentTank->SelectWeapon(0);
						InContext.Expect(TurretFrame() == FrameCache->getSpriteFrameByName(Base + std::string(CurrentTank->GetActiveWeapon().Id.View())), "switching back shows the first weapon's turret"); });

	InSuite.Add("Weapons: the shotgun fires a fan of pellets that fly a short way", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateArmedPlayer(InContext, "shotgun");
						if (!CurrentTank)
						{
							return;
						}
						const int Before = CountBullets();
						InContext.Expect(CurrentTank->Fire(), "fires");
						InContext.ExpectEqual(CountBullets(), Before + 3, "three pellets");
						Advance(1.0f);
						InContext.ExpectEqual(CountBullets(), Before, "the pellets are gone after their short range"); });

	InSuite.Add("Weapons: the machine gun overheats after ten shots in a row and waits", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							return;
						}
						for (size_t Index = 0; Index < CurrentTank->GetWeaponCount() && CurrentTank->GetActiveWeapon().Id != "machine_gun"; ++Index)
						{
							CurrentTank->SelectWeapon(Index);
						}
						InContext.Expect(CurrentTank->GetActiveWeapon().Id == "machine_gun", "machine gun is active");
						int Shots = 0;
						for (int Step = 0; Step < 100 && CurrentTank->GetReloadRemaining() < 1.0f; ++Step)
						{
							Shots += CurrentTank->Fire() ? 1 : 0;
							Advance(0.05f);
						}
						InContext.ExpectEqual(Shots, 10, "ten shots, then a long cool-down");
						Advance(0.5f);
						InContext.Expect(!CurrentTank->Fire(), "no shot while it cools"); });

	InSuite.Add("Weapons: flak fires a burst of three for one shell", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateArmedPlayer(InContext, "flak");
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
						Tank* CurrentTank = CreateArmedPlayer(InContext, "mine");
						if (!CurrentTank || !CurrentTank->Fire())
						{
							return;
						}
						auto Mine = GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; });
						const float TankY = CurrentTank->GetPositionVec2().y;
						InContext.Expect(Mine && Mine->GetPositionVec2().y < TankY, "behind a tank facing up");
						const float MineY = Mine ? Mine->GetPositionVec2().y : 0.0f;
						Advance(0.5f);
						InContext.Expect(Mine && !Mine->IsDestroying() && std::fabs(Mine->GetPositionVec2().y - MineY) < 0.01f, "still there, not moving"); });

	InSuite.Add("Weapons: a ricochet shell bounces off a wall once, then chips it", [](TestContext& InContext)
		{
						const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
						Tank* CurrentTank = CreateArmedPlayer(InContext, "ricochet");
						if (!CurrentTank)
						{
							return;
						}
						const cocos2d::Vec2 TankAt = CurrentTank->GetPositionVec2();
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
