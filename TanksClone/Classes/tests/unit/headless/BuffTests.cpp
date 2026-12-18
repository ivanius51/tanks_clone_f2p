#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/BuffTests.h"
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
void AddBuffTests(TestSuite& InSuite)
{
	InSuite.Add("Buffs: a timed buff runs out", [](TestContext& InContext)
		{
						model::BuffSet CurrentBuffs;
						CurrentBuffs.Add(MakeBuff("a", 1.0f));
						InContext.Expect(!CurrentBuffs.Update(0.5f), "still active after 0.5 s");
						InContext.ExpectEqual(CurrentBuffs.GetActive().Size(), static_cast<size_t>(1), "one active buff");
						InContext.Expect(CurrentBuffs.Update(0.6f), "reports that a buff ran out");
						InContext.Expect(CurrentBuffs.GetActive().IsEmpty(), "nothing active afterwards"); });

	InSuite.Add("Buffs: Has finds an active buff by id", [](TestContext& InContext)
		{
						model::BuffSet CurrentBuffs;
						InContext.Expect(!CurrentBuffs.Has("a"), "no buff yet");
						CurrentBuffs.Add(MakeBuff("a", 1.0f));
						InContext.Expect(CurrentBuffs.Has("a") && !CurrentBuffs.Has("b"), "only the added buff is found"); });

	InSuite.Add("Buffs: adding the same buff again restarts its timer", [](TestContext& InContext)
		{
						model::BuffSet CurrentBuffs;
						CurrentBuffs.Add(MakeBuff("a", 1.0f));
						CurrentBuffs.Update(0.8f);
						CurrentBuffs.Add(MakeBuff("a", 1.0f));
						InContext.ExpectEqual(CurrentBuffs.GetActive().Size(), static_cast<size_t>(1), "still one buff");
						InContext.Expect(!CurrentBuffs.Update(0.5f), "alive: the timer was restarted"); });

	InSuite.Add("Buffs: a stacking buff applies its modifiers once per stack up to MaxStacks", [](TestContext& InContext)
		{
						model::BuffDef Slow{ MakeBuff("slow", 3.0f) };
						Slow.MaxStacks = 2;
						Slow.Modifiers.PushBack(model::StatModifier{});
						model::BuffSet CurrentBuffs;
						CurrentBuffs.Add(Slow);
						CurrentBuffs.Add(Slow);
						CurrentBuffs.Add(Slow);
						InContext.ExpectEqual(CurrentBuffs.GetActive().Size(), static_cast<size_t>(1), "still one buff");
						InContext.ExpectEqual(CurrentBuffs.CollectModifiers().Size(), static_cast<size_t>(2), "two stacks, capped"); });

	InSuite.Add("Buffs: a permanent buff never runs out", [](TestContext& InContext)
		{
						model::BuffSet CurrentBuffs;
						CurrentBuffs.Add(MakeBuff("perm", -1.0f));
						InContext.Expect(!CurrentBuffs.Update(1000.0f), "nothing expires");
						InContext.ExpectEqual(CurrentBuffs.GetActive().Size(), static_cast<size_t>(1), "still active"); });

	InSuite.Add("Buffs: invulnerability and modifiers are reported", [](TestContext& InContext)
		{
						model::BuffSet CurrentBuffs;
						InContext.Expect(!CurrentBuffs.IsInvulnerable(), "not invulnerable at first");

						model::BuffDef Shield{ MakeBuff("shield", 2.0f) };
						Shield.bInvulnerable = true;
						model::BuffDef Fast{ MakeBuff("fast", 2.0f) };
						Fast.Modifiers.PushBack({ model::StatType::Speed, 0.0f, 2.0f });
						CurrentBuffs.Add(Shield);
						CurrentBuffs.Add(Fast);

						InContext.Expect(CurrentBuffs.IsInvulnerable(), "shield makes invulnerable");
						InContext.ExpectEqual(CurrentBuffs.CollectModifiers().Size(), static_cast<size_t>(1), "one modifier collected");
						CurrentBuffs.Remove("shield");
						InContext.Expect(!CurrentBuffs.IsInvulnerable(), "removing the shield ends it"); });
}
} // namespace game::tests
