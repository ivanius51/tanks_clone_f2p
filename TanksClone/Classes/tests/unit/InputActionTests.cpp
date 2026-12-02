#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/InputActionTests.h"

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
void AddInputActionTests(TestSuite& InSuite)
{
	using model::InputAction;
	using model::InputContext;
	using model::Key;

	InSuite.Add("Input: bindings load from config; unknown names are reported and skipped", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(TestInputConfig, "test");
						const model::InputBindings Bindings = model::InputBindings::FromConfig(*Root, true);
						InContext.ExpectEqual(Bindings.GetButtons(InputContext::Gameplay, InputAction::MoveUp).Size(), std::size_t(2), "two buttons on move_up");
						InContext.ExpectEqual(Bindings.GetButtons(InputContext::Gameplay, InputAction::MoveDown).Size(), std::size_t(1), "the known button of move_down stays");
						InContext.ExpectEqual(Bindings.GetErrors().Size(), std::size_t(2), "unknown action and unknown key are reported");
						InContext.Expect(Bindings.GetButtons(InputContext::Gameplay, InputAction::MoveUp)[0] == KeyButton(Key::Up), "config order is kept");
						InContext.Expect(Bindings.HasContext(InputContext::Debug), "debug section read with debug tools");
						InContext.Expect(!model::InputBindings::FromConfig(*Root, false).HasContext(InputContext::Debug), "and ignored without them"); });

	InSuite.Add("Input: Enter, keypad Enter and Space confirm in menus (shipped config)", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(cocos2d::FileUtils::getInstance()->getStringFromFile("configs/input/input.json"), "input.json");
						const model::InputBindings Bindings = model::InputBindings::FromConfig(*Root, false);
						model::InputContextStack Stack(Bindings, InputContext::Menu);
						TArray<model::InputEvent> Events;
						Stack.SetSink([&Events](const model::InputEvent& InEvent) { Events.PushBack(InEvent); });
						for (const auto Code : { cocos2d::EventKeyboard::KeyCode::KEY_ENTER, cocos2d::EventKeyboard::KeyCode::KEY_KP_ENTER, cocos2d::EventKeyboard::KeyCode::KEY_SPACE })
						{
							Events.Clear();
							Stack.OnButton(KeyButton(view::cocos::CocosKeyboardInput::ToKey(Code)), true);
							Stack.OnButton(KeyButton(view::cocos::CocosKeyboardInput::ToKey(Code)), false);
							InContext.Expect(!Events.IsEmpty() && Events[0].Action == InputAction::UiConfirm, "confirm for key code " + std::to_string(static_cast<int>(Code)));
						}
						Events.Clear();
						Stack.OnButton(KeyButton(view::cocos::CocosKeyboardInput::ToKey(cocos2d::EventKeyboard::KeyCode::KEY_LEFT_ARROW)), true);
						InContext.Expect(!Events.IsEmpty() && Events[0].Action == InputAction::UiLeft, "Left adjusts a setting down");
						Events.Clear();
						Stack.OnButton(KeyButton(view::cocos::CocosKeyboardInput::ToKey(cocos2d::EventKeyboard::KeyCode::KEY_RIGHT_ARROW)), true);
						InContext.Expect(!Events.IsEmpty() && Events[0].Action == InputAction::UiRight, "Right adjusts a setting up"); });

	InSuite.Add("Input: a release lost during a fade does not swallow the next press", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(cocos2d::FileUtils::getInstance()->getStringFromFile("configs/input/input.json"), "input.json");
						const model::InputBindings Bindings = model::InputBindings::FromConfig(*Root, false);
						model::InputContextStack Stack(Bindings, InputContext::Menu);
						int Confirms = 0;
						Stack.SetSink([&Confirms](const model::InputEvent& InEvent) { Confirms += InEvent.Action == InputAction::UiConfirm && InEvent.bPressed ? 1 : 0; });
						const model::InputButton Enter = KeyButton(model::Key::Enter);
						Stack.OnButton(Enter, true);
						Stack.ReleaseAll();
						Stack.OnButton(Enter, true);
						InContext.ExpectEqual(Confirms, 2, "Enter confirms again after the fade");
						Stack.ReleaseAll();
						Stack.OnButton(KeyButton(model::Key::Space), true);
						InContext.ExpectEqual(Confirms, 3, "and so does Space"); });

	InSuite.Add("Input: only the active context gets buttons; a button may raise several actions", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(TestInputConfig, "test");
						const model::InputBindings Bindings = model::InputBindings::FromConfig(*Root, false);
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
						InContext.Expect(Events.Size() == 1 && Events[0].Action == InputAction::Pause, "player 2's start pauses"); });

	InSuite.Add("Input: two buttons on one action; hold to fire", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(TestInputConfig, "test");
						const model::InputBindings Bindings = model::InputBindings::FromConfig(*Root, false);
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
						const auto Root = JsonConfigNode::Parse(TestInputConfig, "test");
						const model::InputBindings Bindings = model::InputBindings::FromConfig(*Root, false);
						model::InputContextStack Stack(Bindings, InputContext::Gameplay);
						TArray<model::InputEvent> Events;
						Stack.SetSink([&Events](const model::InputEvent& InEvent) { Events.PushBack(InEvent); });

						Stack.OnButton(KeyButton(Key::Space), true);
						const auto Menu = Stack.Push(InputContext::Menu);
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

	InSuite.Add("Input: contexts are removed by id in any order; key names round-trip", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(TestInputConfig, "test");
						const model::InputBindings Bindings = model::InputBindings::FromConfig(*Root, false);
						model::InputContextStack Stack(Bindings, InputContext::Menu);
						const auto Game = Stack.Push(InputContext::Gameplay);
						const auto Editor = Stack.Push(InputContext::Editor);
						Stack.Remove(Game);
						InContext.Expect(Stack.GetActive() == InputContext::Editor, "the scene that left first does not pop the newer one");
						Stack.Remove(Editor);
						InContext.Expect(Stack.GetActive() == InputContext::Menu, "back to the base");

						InContext.Expect(model::FindKey("keypad_enter") == Key::KeypadEnter && model::FindKey("F12") == Key::F12, "names, any case");
						InContext.Expect(model::GetButtonLabel(KeyButton(Key::Space)) == "SPACE", "HUD label"); });

	InSuite.Add("Input: hints take the button of the last device, with the config's pad label", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({"pad_labels": {"right_trigger": "RT"}, "contexts": {"gameplay": {"fire": [ { "key": "space" }, { "pad": "right_trigger" } ]}}})", "test");
						const model::InputBindings Bindings = model::InputBindings::FromConfig(*Root, false);
						const model::InputButton* const Pad = Bindings.FindButton(InputContext::Gameplay, model::InputAction::Fire, model::InputDevice::Gamepad);
						const model::InputButton* const Keys = Bindings.FindButton(InputContext::Gameplay, model::InputAction::Fire, model::InputDevice::Keyboard);
						InContext.Expect(Pad && Bindings.GetLabel(*Pad) == "RT", "pad label from the config");
						InContext.Expect(Keys && Bindings.GetLabel(*Keys) == "SPACE", "keyboard label");
						InContext.Expect(Bindings.GetErrors().IsEmpty(), "no errors"); });
}
} // namespace game::tests
