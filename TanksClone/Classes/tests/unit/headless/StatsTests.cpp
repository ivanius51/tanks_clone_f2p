#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/StatsTests.h"
#include "tests/unit/headless/HeadlessHelpers.h"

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
#include "core/ConfigReader.h"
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
#include "game/components/Buff.h"
#include "model/stats/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/EnemyCatalogLoader.h"
#include "game/level/LevelDataLoader.h"
#include "game/level/LevelLoader.h"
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
#include "platform/DisplaySettings.h"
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
#include "model/base/ConfigNode.h"
#include "model/base/ResourceId.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
void AddStatsTests(TestSuite& InSuite)
{
	InSuite.Add("Stats: modifiers add first, then multiply", [](TestContext& InContext)
		{
						model::StatSet CurrentStats;
						CurrentStats.SetBase(model::StatType::Damage, 2.0f);
						CurrentStats.ApplyModifiers({ { model::StatType::Damage, 1.0f, 1.0f },{ model::StatType::Damage, 0.0f, 2.0f } });
						InContext.ExpectNear(CurrentStats.Get(model::StatType::Damage), 6.0f, 0.001f, "(2 + 1) * 2");
						InContext.ExpectNear(CurrentStats.GetBase(model::StatType::Damage), 2.0f, 0.001f, "the base value is kept"); });

	InSuite.Add("Stats: several multipliers stack", [](TestContext& InContext)
		{
						model::StatSet CurrentStats;
						CurrentStats.SetBase(model::StatType::ReloadTime, 0.5f);
						CurrentStats.ApplyModifiers({ { model::StatType::ReloadTime, 0.0f, 0.5f },{ model::StatType::ReloadTime, 0.0f, 0.5f } });
						InContext.ExpectNear(CurrentStats.Get(model::StatType::ReloadTime), 0.125f, 0.001f, "0.5 * 0.5 * 0.5");
						CurrentStats.ApplyModifiers({});
						InContext.ExpectNear(CurrentStats.Get(model::StatType::ReloadTime), 0.5f, 0.001f, "no modifiers gives the base value again"); });

	InSuite.Add("Stats: modifiers of other stats do not interfere", [](TestContext& InContext)
		{
						model::StatSet CurrentStats;
						CurrentStats.SetBase(model::StatType::Speed, 100.0f);
						CurrentStats.SetBase(model::StatType::Armor, 1.0f);
						CurrentStats.ApplyModifiers({ { model::StatType::Speed, 0.0f, 1.5f } });
						InContext.ExpectNear(CurrentStats.Get(model::StatType::Speed), 150.0f, 0.001f, "speed changed");
						InContext.ExpectNear(CurrentStats.Get(model::StatType::Armor), 1.0f, 0.001f, "armor untouched"); });

	InSuite.Add("Stats: modifiers are read from config values", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(
							R"([{"stat":"Speed","mul":1.5},{"stat":"NoSuchStat"},{"stat":"MaxAmmo","add":5},{"add":2}])", "test") };
						const auto CurrentModifiers{ StatsLoader::ReadModifiers(*Root) };
						InContext.ExpectEqual(CurrentModifiers.Size(), static_cast<size_t>(2), "unknown and missing stats are skipped");
						if (CurrentModifiers.Size() == 2)
						{
							InContext.Expect(CurrentModifiers[0].Stat == model::StatType::Speed, "first is Speed");
							InContext.ExpectNear(CurrentModifiers[0].Mul, 1.5f, 0.001f, "mul read");
							InContext.ExpectNear(CurrentModifiers[0].Add, 0.0f, 0.001f, "add defaults to 0");
							InContext.Expect(CurrentModifiers[1].Stat == model::StatType::MaxAmmo, "second is MaxAmmo");
							InContext.ExpectNear(CurrentModifiers[1].Add, 5.0f, 0.001f, "add read");
							InContext.ExpectNear(CurrentModifiers[1].Mul, 1.0f, 0.001f, "mul defaults to 1");
						} });

	InSuite.Add("Stats: stat names map to stat types", [](TestContext& InContext)
		{
						model::StatType Stat{ model::StatType::Damage };
						InContext.Expect(EnumFromName("ReloadTime", Stat) && Stat == model::StatType::ReloadTime, "known name");
						InContext.Expect(!EnumFromName("reloadtime", Stat) && Stat == model::StatType::ReloadTime, "names are case sensitive, value untouched");
						const auto NotArray{ JsonConfigNode::Parse(R"({"stat":"Speed"})", "test") };
						InContext.Expect(StatsLoader::ReadModifiers(*NotArray).IsEmpty(), "an object is not a modifier list"); });
}
} // namespace game::tests
