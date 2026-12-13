#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/InputActionHeadlessTests.h"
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
#include "game/components/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/EnemyCatalogLoader.h"
#include "game/level/LevelDataLoader.h"
#include "game/ResourceManifest.h"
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

namespace game::tests
{
void AddInputActionHeadlessTests(TestSuite& InSuite)
{
	using model::InputAction;
	using model::InputContext;
	using model::Key;

	InSuite.Add("Input: bindings load from config; unknown names are reported and skipped", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(TestInputConfig, "test") };
						const model::InputBindings Bindings{ model::InputBindings::FromConfig(*Root, true) };
						InContext.ExpectEqual(Bindings.GetButtons(InputContext::Gameplay, InputAction::MoveUp).Size(), std::size_t(2), "two buttons on move_up");
						InContext.ExpectEqual(Bindings.GetButtons(InputContext::Gameplay, InputAction::MoveDown).Size(), std::size_t(1), "the known button of move_down stays");
						InContext.ExpectEqual(Bindings.GetErrors().Size(), std::size_t(2), "unknown action and unknown key are reported");
						InContext.Expect(Bindings.GetButtons(InputContext::Gameplay, InputAction::MoveUp)[0] == KeyButton(Key::Up), "config order is kept");
						InContext.Expect(Bindings.HasContext(InputContext::Debug), "debug section read with debug tools");
						InContext.Expect(!model::InputBindings::FromConfig(*Root, false).HasContext(InputContext::Debug), "and ignored without them"); });


	InSuite.Add("Input: only the active context gets buttons; a button may raise several actions", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(TestInputConfig, "test") };
						const model::InputBindings Bindings{ model::InputBindings::FromConfig(*Root, false) };
						model::InputContextStack Stack(Bindings, InputContext::Gameplay);
						TArray<model::InputEvent> Events;
						Stack.SetSink([&Events](const model::InputEvent& InEvent) { Events.PushBack(InEvent); });

						Stack.OnButton(KeyButton(Key::Z), true);
						Stack.OnButton(KeyButton(Key::F3), true);
						InContext.Expect(Events.IsEmpty(), "unbound buttons (and the debug key without debug tools) are ignored");

						Stack.OnButton(KeyButton(Key::E), true);
						InContext.ExpectEqual(Events.Size(), std::size_t(2), "e raises ability_1 and switch_weapon");
						Stack.OnButton(KeyButton(Key::E), false);
						InContext.Expect(Events.Size() == 4 && !Events[3].bPressed, "and releases both");

						Events.Clear();
						Stack.OnButton(model::InputButton::FromPad(model::PadButton::Start, 1), true);
						InContext.Expect(Events.IsEmpty(), "player 1's start is not player 2's binding");
						Stack.OnButton(model::InputButton::FromPad(model::PadButton::Start, 2), true);
						InContext.Expect(Events.Size() == 1 && Events[0].Action == InputAction::Pause, "player 2's start pauses");
						InContext.Expect(!Events.IsEmpty() && Events[0].Device == model::InputDevice::Gamepad, "and says it was a pad"); });

	InSuite.Add("Input: two buttons on one action; hold to fire", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(TestInputConfig, "test") };
						const model::InputBindings Bindings{ model::InputBindings::FromConfig(*Root, false) };
						model::InputContextStack Stack(Bindings, InputContext::Gameplay);
						TArray<model::InputEvent> Events;
						Stack.SetSink([&Events](const model::InputEvent& InEvent) { Events.PushBack(InEvent); });

						Stack.OnButton(KeyButton(Key::Up), true);
						Stack.OnButton(KeyButton(Key::W), true);
						Stack.OnButton(KeyButton(Key::Up), false);
						InContext.Expect(Stack.IsHeld(InputAction::MoveUp) && Events.Size() == 1, "still held while w is down; pressed once");
						Stack.OnButton(KeyButton(Key::W), false);
						InContext.Expect(!Stack.IsHeld(InputAction::MoveUp) && Events.Size() == 2 && !Events[1].bPressed, "released with the last button");

						Stack.OnButton(KeyButton(Key::Space), true);
						Stack.OnButton(KeyButton(Key::Space), true);
						InContext.Expect(Stack.IsHeld(InputAction::Fire) && Events.Size() == 3, "fire held; a repeat is not a new press"); });

	InSuite.Add("Input: pushing the menu releases held gameplay actions and blocks gameplay until popped", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(TestInputConfig, "test") };
						const model::InputBindings Bindings{ model::InputBindings::FromConfig(*Root, false) };
						model::InputContextStack Stack(Bindings, InputContext::Gameplay);
						TArray<model::InputEvent> Events;
						Stack.SetSink([&Events](const model::InputEvent& InEvent) { Events.PushBack(InEvent); });

						Stack.OnButton(KeyButton(Key::Space), true);
						const auto Menu{ Stack.Push(InputContext::Menu) };
						InContext.Expect(Stack.GetActive() == InputContext::Menu, "menu on top");
						InContext.Expect(!Stack.IsHeld(InputAction::Fire) && Events.Size() == 2 && !Events[1].bPressed, "fire released when the menu opens");

						Events.Clear();
						Stack.OnButton(KeyButton(Key::Space), false);
						Stack.OnButton(KeyButton(Key::Space), true);
						InContext.Expect(Events.Size() == 1 && Events[0].Action == InputAction::UiConfirm, "space confirms in the menu, never fires");
						Stack.OnButton(KeyButton(Key::Space), false);

						Events.Clear();
						Stack.OnButton(KeyButton(Key::Escape), true);
						InContext.Expect(!Events.IsEmpty() && Events[0].Action == InputAction::UiBack, "Esc is back in the menu");
						Stack.Remove(Menu);
						Stack.OnButton(KeyButton(Key::Escape), false);
						Stack.OnButton(KeyButton(Key::Escape), true);
						InContext.Expect(Stack.GetActive() == InputContext::Gameplay && Events.Back().Action == InputAction::Pause && Events.Back().bPressed,
							"after the pop Esc pauses again; nothing stays stuck"); });


	InSuite.Add("Input: hints take the button of the last device, with the config's pad label", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(R"({"pad_labels": {"right_trigger": "RT"}, "contexts": {"gameplay": {"fire": [ { "key": "space" }, { "pad": "right_trigger" } ]}}})", "test") };
						const model::InputBindings Bindings{ model::InputBindings::FromConfig(*Root, false) };
						const model::InputButton* const Pad = Bindings.FindButton(InputContext::Gameplay, model::InputAction::Fire, model::InputDevice::Gamepad);
						const model::InputButton* const Keys = Bindings.FindButton(InputContext::Gameplay, model::InputAction::Fire, model::InputDevice::Keyboard);
						InContext.Expect(Pad && Bindings.GetLabel(*Pad) == "RT", "pad label from the config");
						InContext.Expect(Keys && Bindings.GetLabel(*Keys) == "SPACE", "keyboard label");
						InContext.Expect(Bindings.GetErrors().IsEmpty(), "no errors"); });
}
} // namespace game::tests
