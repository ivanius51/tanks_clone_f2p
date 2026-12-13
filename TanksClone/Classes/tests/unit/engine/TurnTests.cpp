#include "tests/unit/engine/TurnTests.h"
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
#include "model/base/ConfigNode.h"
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
namespace
{
	// How much of its box a tank keeps, as its config says.
	float BodyShare(const char* const InPath)
	{
		return GameContext::Get<ConfigReader>().GetConfig(InPath).GetValueOr("body_radius_share", 1.0f);
	}
}

void AddTurnTests(TestSuite& InSuite)
{
	using model::TurnState;


	InSuite.Add("Cloaker: the tank turns nearly invisible, and a hit shows it", [](TestContext& InContext)
		{
						Vehicle* Cloaker{ CreateTankAt(InContext, "configs/test/vehicles/cloaker_vehicle.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 3.5f)) };
						if (!Cloaker)
						{
							return;
						}
						Advance(1.0f);
						InContext.Expect(tests::NodeOf(*Cloaker)->getOpacity() < 60, "nearly invisible");
						Cloaker->ApplyDamage(1, ETeam::Player);
						Advance(2.0f / 60.0f);
						InContext.ExpectEqual(static_cast<int>(tests::NodeOf(*Cloaker)->getOpacity()), 255, "seen after a hit"); });


	InSuite.Add("Collision size: a config can fix the box in tiles, whatever the sprite frame size is", [](TestContext& InContext)
		{
						Vehicle* Plain{ CreateTankAt(InContext, "configs/test/vehicles/engineer_vehicle.json", cocos2d::Vec2(TileSize * 2.5f, TileSize * 3.5f)) };
						Vehicle* Small{ CreateTankAt(InContext, "configs/test/vehicles/small_collision_vehicle.json", cocos2d::Vec2(TileSize * 6.5f, TileSize * 3.5f)) };
						if (!Plain || !Small)
						{
							return;
						}
						InContext.ExpectNear(Small->GetCollisionRect().Size.X, TileSize * 0.5f * BodyShare("configs/test/vehicles/small_collision_vehicle.json"), 0.01f, "the configured width");
						InContext.ExpectNear(Small->GetCollisionRect().Size.Y, TileSize * 0.5f * BodyShare("configs/test/vehicles/small_collision_vehicle.json"), 0.01f, "the configured height");
						InContext.Expect(Plain->GetCollisionRect().Size.X > TileSize * 0.5f, "without the keys the sprite decides");
						tests::NodeOf(*Small)->setScale(tests::NodeOf(*Small)->getScale() * 2.0f);
						InContext.ExpectNear(Small->GetCollisionRect().Size.X, TileSize * 0.5f * BodyShare("configs/test/vehicles/small_collision_vehicle.json"), 0.01f, "the sprite scale does not change it"); });

	InSuite.Add("Collision size: the box in the config equals what the sprite frame gives", [](TestContext& InContext)
		{
						for (const char* const Path : { "configs/objects/movables/tanks/player.json", "configs/objects/movables/tanks/enemies/Basic.json", "configs/objects/movables/tanks/enemies/Boss.json" })
						{
							Vehicle* CurrentTank{ CreateTankAt(InContext, Path, cocos2d::Vec2(TileSize * 4.5f, TileSize * 3.5f)) };
							auto* Sprite{ CurrentTank ? CheckedCast<cocos2d::Sprite>(tests::NodeOf(*CurrentTank)) : nullptr };
							if (!Sprite || !Sprite->getSpriteFrame())
							{
								continue;
							}
							const cocos2d::Size Frame{ Sprite->getSpriteFrame()->getRect().size };
							const float Side{ std::min(Frame.width * Sprite->getScaleX(), Frame.height * Sprite->getScaleY()) * BodyShare(Path) };
							InContext.ExpectNear(CurrentTank->GetCollisionRect().Size.X, Side, 0.5f, std::string(Path) + ": width");
							InContext.ExpectNear(CurrentTank->GetCollisionRect().Size.Y, Side, 0.5f, std::string(Path) + ": height");
						} });
}
} // namespace game::tests
