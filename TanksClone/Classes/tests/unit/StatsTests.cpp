#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/StatsTests.h"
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
void AddStatsTests(TestSuite& InSuite)
{
	InSuite.Add("Stats: modifiers add first, then multiply", [](TestContext& InContext)
		{
						StatSet CurrentStats;
						CurrentStats.SetBase(StatType::Damage, 2.0f);
						CurrentStats.ApplyModifiers({ { StatType::Damage, 1.0f, 1.0f },{ StatType::Damage, 0.0f, 2.0f } });
						InContext.ExpectNear(CurrentStats.Get(StatType::Damage), 6.0f, 0.001f, "(2 + 1) * 2");
						InContext.ExpectNear(CurrentStats.GetBase(StatType::Damage), 2.0f, 0.001f, "the base value is kept"); });

	InSuite.Add("Stats: several multipliers stack", [](TestContext& InContext)
		{
						StatSet CurrentStats;
						CurrentStats.SetBase(StatType::ReloadTime, 0.5f);
						CurrentStats.ApplyModifiers({ { StatType::ReloadTime, 0.0f, 0.5f },{ StatType::ReloadTime, 0.0f, 0.5f } });
						InContext.ExpectNear(CurrentStats.Get(StatType::ReloadTime), 0.125f, 0.001f, "0.5 * 0.5 * 0.5");
						CurrentStats.ApplyModifiers({});
						InContext.ExpectNear(CurrentStats.Get(StatType::ReloadTime), 0.5f, 0.001f, "no modifiers gives the base value again"); });

	InSuite.Add("Stats: modifiers of other stats do not interfere", [](TestContext& InContext)
		{
						StatSet CurrentStats;
						CurrentStats.SetBase(StatType::Speed, 100.0f);
						CurrentStats.SetBase(StatType::Armor, 1.0f);
						CurrentStats.ApplyModifiers({ { StatType::Speed, 0.0f, 1.5f } });
						InContext.ExpectNear(CurrentStats.Get(StatType::Speed), 150.0f, 0.001f, "speed changed");
						InContext.ExpectNear(CurrentStats.Get(StatType::Armor), 1.0f, 0.001f, "armor untouched"); });

	InSuite.Add("Stats: modifiers are read from config values", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(
							R"([{"stat":"Speed","mul":1.5},{"stat":"NoSuchStat"},{"stat":"MaxAmmo","add":5},{"add":2}])", "test");
						const auto CurrentModifiers = StatsLoader::ReadModifiers(*Root);
						InContext.ExpectEqual(CurrentModifiers.Size(), static_cast<size_t>(2), "unknown and missing stats are skipped");
						if (CurrentModifiers.Size() == 2)
						{
							InContext.Expect(CurrentModifiers[0].Stat == StatType::Speed, "first is Speed");
							InContext.ExpectNear(CurrentModifiers[0].Mul, 1.5f, 0.001f, "mul read");
							InContext.ExpectNear(CurrentModifiers[0].Add, 0.0f, 0.001f, "add defaults to 0");
							InContext.Expect(CurrentModifiers[1].Stat == StatType::MaxAmmo, "second is MaxAmmo");
							InContext.ExpectNear(CurrentModifiers[1].Add, 5.0f, 0.001f, "add read");
							InContext.ExpectNear(CurrentModifiers[1].Mul, 1.0f, 0.001f, "mul defaults to 1");
						} });

	InSuite.Add("Stats: stat names map to stat types", [](TestContext& InContext)
		{
						StatType Stat = StatType::Damage;
						InContext.Expect(EnumFromName("ReloadTime", Stat) && Stat == StatType::ReloadTime, "known name");
						InContext.Expect(!EnumFromName("reloadtime", Stat) && Stat == StatType::ReloadTime, "names are case sensitive, value untouched");
						const auto NotArray = JsonConfigNode::Parse(R"({"stat":"Speed"})", "test");
						InContext.Expect(StatsLoader::ReadModifiers(*NotArray).IsEmpty(), "an object is not a modifier list"); });
}
} // namespace game::tests
