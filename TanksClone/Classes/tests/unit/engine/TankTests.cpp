#include "tests/unit/engine/TankTests.h"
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
void AddTankTests(TestSuite& InSuite)
{
	InSuite.Add("Tank tilt: a body offset moves the drawn tank that way on screen in every facing", [](TestContext& InContext)
		{
			const view::cocos::TankTilt Tilt{ view::cocos::TankTiltSettings() };
			model::DepthLookSettings Depth;
			Depth.GetCamera().SetPitchDeg(60.0f);
			constexpr float TestTileSize{ 32.0f };
			const cocos2d::Size HullSize(32.0f, 29.0f);
			const cocos2d::Vec2 Middle(HullSize.width / 2, HullSize.height / 2);
			for (const float Rotation : { 0.0f, 90.0f, 180.0f, 270.0f })
			{
				cocos2d::Sprite* const Hull = cocos2d::Sprite::create();
				Hull->setContentSize(HullSize);
				Hull->setPosition(200.0f, 200.0f);
				Hull->setRotation(Rotation);
				GetSandbox(InContext)->addChild(Hull);
				Tilt.Update(*Hull, Depth, TestTileSize);
				const cocos2d::Vec2 Rest{ Hull->convertToWorldSpace(Middle) };
				Tilt.Update(*Hull, Depth, TestTileSize, model::Vec2f(0.1f, -0.05f));
				const cocos2d::Vec2 Moved{ Hull->convertToWorldSpace(Middle) - Rest };
				InContext.ExpectNear(Moved.x, 3.2f, 0.05f, "sideways as asked");
				InContext.ExpectNear(Moved.y, -1.6f, 0.05f, "down as asked");
				Hull->removeFromParent();
			} });

	InSuite.Add("Tank tilt: the turret rises straight up on screen by the same height in every facing", [](TestContext& InContext)
		{
						const view::cocos::TankTilt Tilt{ view::cocos::TankTiltSettings() };
						model::DepthLookSettings Depth;
						Depth.GetCamera().SetPitchDeg(60.0f);
						Depth.GetHeights().SetCaster(model::EDepthCaster::Turret, 0.2f);
						Depth.GetLight().SetAzimuthDeg(135.0f);
						Depth.GetLight().SetElevationDeg(45.0f);
						constexpr float TestTileSize{ 32.0f };
						const float ExpectedLift{ Depth.GetCamera().GetLift(0.2f) * TestTileSize };
						const cocos2d::Size HullSize(32.0f, 29.0f);
						for (const float Rotation : { 0.0f, 90.0f, 180.0f, 270.0f })
						{
							cocos2d::Sprite* const Hull = cocos2d::Sprite::create();
							Hull->setContentSize(HullSize);
							Hull->setPosition(200.0f, 200.0f);
							Hull->setRotation(Rotation);
							GetSandbox(InContext)->addChild(Hull);
							cocos2d::Sprite* const Turret = cocos2d::Sprite::create();
							Turret->setContentSize(cocos2d::Size(16.0f, 16.0f));
							Turret->setName("turret");
							Turret->setPosition(HullSize.width / 2, HullSize.height / 2);
							Hull->addChild(Turret, 10);
							Tilt.Update(*Hull, Depth, TestTileSize);
							const cocos2d::Vec2 Center{ Hull->convertToWorldSpace(cocos2d::Vec2(HullSize.width / 2, HullSize.height / 2)) };
							const cocos2d::Vec2 TurretAt{ Turret->convertToWorldSpace(cocos2d::Vec2(8.0f, 8.0f)) };
							const cocos2d::Vec2 Lift{ TurretAt - Center };
							InContext.ExpectNear(Lift.x, 0.0f, 0.05f, "no sideways drift");
							InContext.ExpectNear(Lift.y, ExpectedLift, 0.05f, "the lift is the camera's lift of the turret height");
							const cocos2d::Node* const Shadow = Hull->getChildByName("tilt_turret_shadow");
							if (Shadow)
							{
								const cocos2d::Vec2 Fall{ Shadow->convertToWorldSpace(cocos2d::Vec2(8.0f, 8.0f)) - Hull->convertToWorldSpace(Turret->getPosition() + cocos2d::Vec2(8.0f, 8.0f)) };
								const model::Vec2f Expected{ Depth.GetSpriteShadow(0.2f) * TestTileSize + model::Vec2f(0.0f, ExpectedLift) };
								InContext.Expect(std::abs(Fall.x - Expected.X) < 0.05f && std::abs(Fall.y - Expected.Y) < 0.05f, "the turret shadow is the drawn turret moved away from the light, the same in every facing");
							}
							InContext.Expect(Shadow != nullptr, "the turret has a shadow");
							Hull->removeFromParent();
						} });
}
} // namespace game::tests
