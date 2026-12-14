#include "tests/unit/engine/InputActionTests.h"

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
#include "services/InputManager.h"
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
void AddInputActionTests(TestSuite& InSuite)
{
	using model::InputAction;
	using model::InputContext;
	using model::Key;


	InSuite.Add("Input: Enter, keypad Enter and Space confirm in menus (shipped config)", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(cocos2d::FileUtils::getInstance()->getStringFromFile("configs/input/input.json"), "input.json") };
						const model::InputBindings Bindings{ model::InputBindings::FromConfig(*Root, false) };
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

	InSuite.Add("Input: a clicked hint raises its action once and keeps the last device", [](TestContext& InContext)
		{
			InputManager& Input{ GameContext::Get<InputManager>() };
			auto* const Hints{ CheckedCast<view::cocos::LayoutWidget>(view::cocos::widgets::CreateControlHints()) };
			TArray<model::InputEvent> Events;
			const model::InputDevice Device{ Input.GetLastDevice() };
			const auto Listener{ Input.AddListener([&Events](const model::InputEvent& InEvent)
				{ Events.PushBack(InEvent); }) };
			const auto Key = [Hints](const char* const InHint, const char* const InKey)
			{ return Hints->FindWidget(InHint)->FindWidget(InKey); };
			const std::pair<view::cocos::LayoutWidget*, model::InputAction> Buttons[]{
				{ Hints->FindWidget("select"), model::InputAction::UiConfirm },
				{ Hints->FindWidget("back"), model::InputAction::UiBack },
				{ Key("change", "key"), model::InputAction::UiLeft },
				{ Key("change", "key_right"), model::InputAction::UiRight },
				{ Key("tabs", "key"), model::InputAction::PrevTab },
				{ Key("tabs", "key_right"), model::InputAction::NextTab }
			};
			for (const auto& [Button, Action] : Buttons)
			{
				Events.Clear();
				InContext.Expect(Button->Click(), "the hint is a button");
				InContext.Expect(Events.Size() == 2 && Events[0].Action == Action && Events[0].bPressed && !Events[1].bPressed, "pressed and released once");
			}
			Input.RemoveListener(Listener);
			InContext.Expect(Input.GetLastDevice() == Device, "the prompts do not change"); });
	InSuite.Add("Input: a hold button fires only after being held", [](TestContext& InContext)
		{
			int Fired{ 0 };
			auto* const Button{ view::cocos::widgets::Button::create("Yes", cocos2d::Size(200.0f, 52.0f), [&Fired]()
				{ ++Fired; }) };
			Button->SetTrigger(model::ActionTrigger::Hold);
			InContext.Expect(Button->IsHoldButton(), "it has a ring");
			Button->StartHold();
			Button->update(0.2f);
			Button->EndHold();
			InContext.ExpectEqual(Fired, 0, "a tap does nothing");
			Button->StartHold();
			Button->update(1.0f);
			Button->update(1.0f);
			Button->EndHold();
			InContext.ExpectEqual(Fired, 1, "held: once");
			Button->StartHold();
			Button->SetEnabled(false);
			Button->update(1.0f);
			InContext.ExpectEqual(Fired, 1, "disabled mid-hold: nothing"); });
	InSuite.Add("Input: a release lost during a fade does not swallow the next press", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(cocos2d::FileUtils::getInstance()->getStringFromFile("configs/input/input.json"), "input.json") };
						const model::InputBindings Bindings{ model::InputBindings::FromConfig(*Root, false) };
						model::InputContextStack Stack(Bindings, InputContext::Menu);
						int Confirms{ 0 };
						Stack.SetSink([&Confirms](const model::InputEvent& InEvent) { Confirms += InEvent.Action == InputAction::UiConfirm && InEvent.bPressed ? 1 : 0; });
						const model::InputButton Enter{ KeyButton(model::Key::Enter) };
						Stack.OnButton(Enter, true);
						Stack.ReleaseAll();
						Stack.OnButton(Enter, true);
						InContext.ExpectEqual(Confirms, 2, "Enter confirms again after the fade");
						Stack.ReleaseAll();
						Stack.OnButton(KeyButton(model::Key::Space), true);
						InContext.ExpectEqual(Confirms, 3, "and so does Space"); });


	InSuite.Add("Input: contexts are removed by id in any order; key names round-trip", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(TestInputConfig, "test") };
						const model::InputBindings Bindings{ model::InputBindings::FromConfig(*Root, false) };
						model::InputContextStack Stack(Bindings, InputContext::Menu);
						const auto Game{ Stack.Push(InputContext::Gameplay) };
						const auto Editor{ Stack.Push(InputContext::Editor) };
						Stack.Remove(Game);
						InContext.Expect(Stack.GetActive() == InputContext::Editor, "the scene that left first does not pop the newer one");
						Stack.Remove(Editor);
						InContext.Expect(Stack.GetActive() == InputContext::Menu, "back to the base");

						InContext.Expect(model::FindKey("keypad_enter") == Key::KeypadEnter && model::FindKey("F12") == Key::F12, "names, any case");
						InContext.Expect(model::GetButtonLabel(KeyButton(Key::Space)) == "SPACE", "HUD label"); });
}
} // namespace game::tests
