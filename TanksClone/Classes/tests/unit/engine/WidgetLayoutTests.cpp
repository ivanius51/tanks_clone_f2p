#include "tests/unit/engine/WidgetLayoutTests.h"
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
void AddWidgetLayoutTests(TestSuite& InSuite)
{
	InSuite.Add("UiWidget: show_if flags, repeated list items, texts of inner widgets and click handlers", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(R"({"layout":"column","gap":4,"main_align":"start","cross_align":"start","children":[
				{"id":"list","type":"widget","widget":"editor_list","item":"list_item","stretch":true},
				{"id":"plain","type":"widget","widget":"editor_list","stretch":true},
				{"id":"extra","type":"widget","widget":"editor_button","show_if":"more","text_keys":{"text":"EDITOR_SAVE"}},
				{"id":"lit","type":"widget","widget":"editor_button","texts":{"text":"Hello"}}]})", "test") };
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def{ viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing) };
						InContext.Expect(Missing.IsEmpty() && Def.Children[0].Item == "list_item" && Def.Children[2].ShowIf == "more", "show_if and item are read");
						InContext.Expect(Def.Children[3].SubTexts.Size() == 1 && Def.Children[2].SubTextKeys.Size() == 1, "texts and text_keys are read");
						const model::JsonValue Saved{ Def.ToConfig() };
						bool bParsed{ false };
						const auto Again{ JsonConfigNode::Parse(Saved.ToString(), "again", &bParsed) };
						InContext.Expect(bParsed && viewmodel::WidgetDef::FromConfig(*Again, "demo", Missing).ToConfig() == Saved, "they survive a save");

						auto* const Panel = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Panel != nullptr, "the widget is built");
						if (!Panel)
						{
							return;
						}
						Panel->SetFixedSize(cocos2d::Size(200.0f, 0.0f));
						InContext.Expect(Panel->FindWidgetPath("lit")->GetText("text") == "Hello", "a literal text reaches the label of the inner widget");
						InContext.Expect(Panel->FindWidgetPath("extra")->GetText("text") == GameContext::Get<StringsManager>().GetString("EDITOR_SAVE"), "a string id is looked up");
						const float WithExtra{ Panel->getContentSize().height };
						Panel->SetFlag("more", false);
						InContext.Expect(!Panel->FindWidget("extra")->isVisible() && Panel->getContentSize().height < WithExtra, "a false flag hides the child and its room");
						Panel->SetFlag("more", true);
						InContext.Expect(Panel->FindWidget("extra")->isVisible() && Panel->getContentSize().height == WithExtra, "a true flag shows it again");

						const float Empty{ Panel->getContentSize().height };
						const TArray<view::cocos::LayoutWidget*> Rows{ Panel->SetListCount("list", 3) };
						InContext.ExpectEqual(Rows.Size(), static_cast<std::size_t>(3), "the list holds the asked number of items");
						InContext.Expect(Panel->getContentSize().height > Empty, "and grows with them");
						InContext.Expect(!Rows.IsEmpty() && std::abs(Rows[0]->getContentSize().width - 200.0f) < 0.5f, "list items stretch over the width");
						InContext.ExpectEqual(Panel->SetListCount("list", 1).Size(), static_cast<std::size_t>(1), "asking again replaces the items");
						InContext.Expect(Panel->SetListCount("plain", 2).IsEmpty(), "a child without an item widget is no list");

						int Clicks{ 0 };
						Panel->BindClick("lit", [&Clicks]() { ++Clicks; });
						view::cocos::LayoutWidget* const Lit = Panel->FindWidgetPath("lit");
						InContext.Expect(Lit->HasClickHandler() && Lit->Click() && Clicks == 1, "a bound handler runs on a click");
						Lit->SetEnabled(false);
						InContext.Expect(!Lit->Click() && Clicks == 1 && !Lit->IsEnabled(), "a disabled widget ignores it"); });

	InSuite.Add("UiWidget: clip, touchable and per-axis scale are read and saved; a slider follows its value", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(R"({"layout":"stack","clip":true,"touchable":false,"children":[{"id":"a","type":"spacer","scale_x":2,"scale_y":0.5}]})", "test") };
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def{ viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing) };
						InContext.Expect(Def.bClip && !Def.bTouchable && Def.Children[0].ScaleX == 2.0f && Def.Children[0].ScaleY == 0.5f, "the keys are read");
						const model::JsonValue Saved{ Def.ToConfig() };
						bool bParsed{ false };
						const auto Again{ JsonConfigNode::Parse(Saved.ToString(), "again", &bParsed) };
						InContext.Expect(bParsed && viewmodel::WidgetDef::FromConfig(*Again, "demo", Missing).ToConfig() == Saved, "and survive a save");

						auto* const Untouchable = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Untouchable != nullptr, "the widget is built");
						if (Untouchable)
						{
							Untouchable->SetClickHandler([]() {});
							InContext.Expect(!Untouchable->HasClickHandler() && !Untouchable->IsHoverable(), "a widget with touchable false takes no click");
						}

						auto* const Slider = view::cocos::LayoutWidget::Create("slider");
						InContext.Expect(Slider != nullptr, "the slider widget is built");
						if (!Slider)
						{
							return;
						}
						Slider->SetFixedSize(cocos2d::Size(100.0f, 0.0f));
						Slider->SetSliderValue(0.25f);
						InContext.ExpectNear(Slider->GetSliderValue(), 0.25f, 0.0001f, "it keeps its value");
						InContext.ExpectNear(Slider->GetPartShownFraction("fill"), 0.25f, 0.0001f, "the fill follows it");
						const float LowKnob{ Slider->FindPart("knob")->getPositionX() };
						Slider->SetSliderValue(0.75f);
						InContext.Expect(LowKnob < 0.0f && Slider->FindPart("knob")->getPositionX() > 0.0f, "the knob moves along the track");
						Slider->SetSliderValue(3.0f);
						InContext.ExpectNear(Slider->GetSliderValue(), 1.0f, 0.0001f, "a value past the end is clamped"); });

	InSuite.Add("WidgetLayout: a pivot puts a child outside its anchor; UiWidget: the upgrade node and panel build", [](TestContext& InContext)
		{
						model::LayoutRules Anchored;
						Anchored.Kind = model::LayoutKind::Anchor;
						Anchored.FixedSize = model::Vec2f(100.0f, 100.0f);
						TArray<model::LayoutChild> Items(2);
						Items[0].Size = Items[1].Size = model::Vec2f(20.0f, 10.0f);
						Items[0].Anchor = Items[1].Anchor = model::Vec2f(0.5f, 0.0f);
						Items[1].Pivot = model::Vec2f(0.5f, 1.0f);
						Items[1].bHasPivot = true;
						model::widget_layout::Arrange(Anchored, Items);
						InContext.ExpectNear(Items[0].Position.Y, -45.0f, 0.001f, "without a pivot the child stays inside the bottom edge");
						InContext.ExpectNear(Items[1].Position.Y, -55.0f, 0.001f, "with the top as pivot it hangs below the bottom edge");

						auto* const Node = view::cocos::WidgetFactory::Create(ids::widgets::UpgradeNode);
						auto* const Panel = view::cocos::WidgetFactory::Create(ids::widgets::UpgradePanel);
						InContext.Expect(Node != nullptr && Panel != nullptr, "the upgrade widget files are registered");
						if (Node)
						{
							Node->SetFixedSize(cocos2d::Size(76.0f, 76.0f));
							Node->FindWidget("caption")->SetText("text", "Armor");
							Node->FindWidget("badge")->SetText("price", "120");
							InContext.ExpectNear(Node->getContentSize().width, 76.0f, 0.001f, "the node keeps its fixed size with the name and cost inside");
							InContext.Expect(Node->FindWidget("caption")->getPositionY() > 0.0f && Node->FindWidget("badge")->getPositionY() < 0.0f, "the name sits in the top of the disc and the cost in the bottom");
						} });


	InSuite.Add("UiWidget: the universal keycap shows a picture when the frame exists and the text cap otherwise", [](TestContext& InContext)
		{
						auto* const Text = view::cocos::WidgetFactory::CreateKeycap("Q", "no_such_prompt_frame");
						InContext.Expect(Text && Text->FindWidget("cap") && Text->FindWidget("cap")->GetText("text") == "Q", "a missing picture falls back to the key name");
						auto* const Picture = view::cocos::WidgetFactory::CreateKeycap("ENTER", "keyboard_enter");
						InContext.Expect(Picture && Picture->getContentSize().width > 0.0f, "a keycap with a picture is built"); });

	InSuite.Add("LayoutWidget: widget files load, and the layout follows the text", [](TestContext& InContext)
		{
						const UiStyle& Style{ GameContext::Get<UiStyle>() };
						InContext.Expect(Style.FindWidget(ids::widgets::Keycap) && Style.FindWidget(ids::widgets::Button) && Style.FindWidget(ids::widgets::Icon), "the shipped widget files are registered");

						auto* const Short = view::cocos::WidgetFactory::Create(ids::widgets::KeycapText);
						auto* const Long = view::cocos::WidgetFactory::Create(ids::widgets::KeycapText);
						if (Short && Long)
						{
							Short->SetText("text", "W");
							Long->SetText("text", "Left Shift Key");
						}
						InContext.Expect(Short && Long, "keycaps are created");
						if (Short && Long)
						{
							InContext.ExpectNear(Short->getContentSize().width, Long->getContentSize().width, 0.001f, "a keycap keeps its width for any key name");
							InContext.Expect(Long->FindLabel("text")->getScale() < 1.0f && Short->FindLabel("text")->getScale() == 1.0f, "only the long name shrinks");
						}

						const auto Root{ JsonConfigNode::Parse(R"({"layout":"row","gap":8,"padding":[10,4],"children":[
				{"id":"gap","type":"spacer","size":[20,20]},{"id":"text","type":"label","text":"A","font_size":20}]})", "test") };
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def{ viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing) };
						auto* const Wide = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Wide != nullptr && Missing.IsEmpty(), "an inline widget is built");
						if (Wide)
						{
							const float Before{ Wide->getContentSize().width };
							const float GapBefore{ Wide->FindPart("gap")->getPositionX() };
							Wide->SetText("text", "A much longer caption");
							InContext.Expect(Wide->getContentSize().width > Before + 20.0f, "a longer text makes the widget wider");
							InContext.Expect(Wide->FindPart("gap")->getPositionX() < GapBefore - 10.0f, "and the children are placed again, as one centred group");
							const cocos2d::Label* const Text = Wide->FindLabel("text");
							InContext.ExpectNear(Text->getPositionX() + Text->getContentSize().width / 2, Wide->getContentSize().width / 2 - 10.0f, 0.01f, "the text ends at the right padding");
						} });

	InSuite.Add("UiWidget: a hidden child takes no room, an appended node is measured, a wrapping label follows the width", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(R"({"layout":"column","gap":10,"size":[200,0],"padding":[10,10],"children":[
				{"id":"head","type":"spacer","size":[10,20]},{"id":"note","type":"label","font_size":16,"wrap":true,"text":"one two three four five six seven eight nine ten eleven twelve thirteen"},
				{"id":"tail","type":"spacer","size":[10,30]}]})", "test") };
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def{ viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing) };
						auto* const Panel = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Panel != nullptr && Missing.IsEmpty(), "the widget is built");
						if (!Panel)
						{
							return;
						}
						const float WithNote{ Panel->getContentSize().height };
						InContext.Expect(Panel->FindLabel("note")->getContentSize().width <= 180.0f + 0.5f, "a wrapping label stays inside the inner width");
						Panel->SetPartVisible("note", false);
						const float Without{ Panel->getContentSize().height };
						InContext.ExpectNear(Without, 20.0f + 10.0f + 30.0f + 20.0f, 0.001f, "a hidden child leaves neither room nor a gap");
						InContext.Expect(WithNote > Without, "and shows again with it");
						auto* const Extra = cocos2d::Node::create();
						Extra->setContentSize(cocos2d::Size(50.0f, 40.0f));
						Panel->AppendNode(Extra);
						InContext.ExpectNear(Panel->getContentSize().height, Without + 10.0f + 40.0f, 0.001f, "an appended node takes its content size and a gap");
						Panel->RemoveAppendedNodes();
						InContext.ExpectNear(Panel->getContentSize().height, Without, 0.001f, "and leaves again"); });

	InSuite.Add("UiWidget: editor widgets (dock, tabs, tile grid, menu) build, the dock header pushes its handle to the end, parts dim and recolour", [](TestContext& InContext)
		{
						auto* const Dock = view::cocos::WidgetFactory::Create(ids::widgets::Dock);
						InContext.Expect(Dock != nullptr, "the dock widget file is registered");
						if (!Dock)
						{
							return;
						}
						Dock->SetFixedSize(cocos2d::Size(300.0f, 200.0f));
						auto* const Header = Dock->FindWidget("header");
						auto* const Handle = Header ? Header->FindWidget("handle") : nullptr;
						InContext.Expect(Handle != nullptr, "the header holds the collapse handle");
						if (Handle)
						{
							Handle->SetText("text", "<");
							const float HeaderHalf{ Header->getContentSize().width / 2.0f };
							InContext.ExpectNear(Handle->getPositionX(), HeaderHalf - Handle->getContentSize().width / 2.0f, 0.5f, "the handle sits at the right end of the header");
							InContext.Expect(Header->getContentSize().width > 230.0f && Header->getContentSize().width < 300.0f, "and the header stretches over the dock width");
						}
						auto* const Tab = view::cocos::WidgetFactory::Create(ids::widgets::Tab);
						InContext.Expect(Tab != nullptr, "the tab widget file is registered");
						if (Tab)
						{
							Tab->SetText("text", "Library");
							const float Width{ Tab->getContentSize().width };
							Tab->SetText("text", "Library and more");
							InContext.Expect(Tab->getContentSize().width > Width, "a tab follows its text");
							Tab->SetPartOpacity("background", 0.25f);
							Tab->SetPartColors("background", "selection", "accent");
							InContext.ExpectNear(static_cast<float>(Tab->FindPart("background")->getOpacity()), 64.0f, 1.0f, "a part can be dimmed");
						}
						auto* const Grid = view::cocos::WidgetFactory::Create(ids::widgets::TileGrid);
						InContext.Expect(Grid != nullptr, "the tile grid widget file is registered");
						if (Grid)
						{
							for (int Index = 0; Index < 8; ++Index)
							{
								Grid->AppendNode(view::cocos::WidgetFactory::Create(ids::widgets::Tile));
							}
							const float Tile{ view::cocos::WidgetFactory::Create(ids::widgets::Tile)->getContentSize().width };
							InContext.ExpectNear(Grid->getContentSize().width, Tile * 6.0f + 6.0f * 5.0f, 0.5f, "tiles wrap after six columns");
							InContext.ExpectNear(Grid->getContentSize().height, Tile * 2.0f + 6.0f, 0.5f, "into two rows");
						}
						for (const std::string_view Id : { ids::widgets::ListItem, ids::widgets::MenuItem, ids::widgets::MenuSeparator, ids::widgets::ContextMenu })
						{
							InContext.Expect(view::cocos::WidgetFactory::Create(Id) != nullptr, std::string(Id) + " is registered");
						} });

	InSuite.Add("UiWidget: text keeps within max_width (shrinks, then cuts with an ellipsis at min_scale) and max_chars cuts", [](TestContext& InContext)
		{
						auto* const Node = view::cocos::WidgetFactory::Create(ids::widgets::UpgradeNode);
						InContext.Expect(Node != nullptr, "the upgrade node widget is registered");
						if (!Node)
						{
							return;
						}
						Node->FindWidget("caption")->SetText("text", "Hi");
						const float ShortWidth{ Node->FindWidget("caption")->FindLabel("text")->getContentSize().width * Node->FindWidget("caption")->FindLabel("text")->getScale() };
						InContext.Expect(ShortWidth > 0.0f && Node->FindWidget("caption")->FindLabel("text")->getScale() == 1.0f, "a short caption keeps its size");
						Node->FindWidget("caption")->SetText("text", "An extremely long upgrade name that cannot possibly fit in the node");
						const cocos2d::Label* const Long = Node->FindWidget("caption")->FindLabel("text");
						const float Shown{ Long->getContentSize().width * Long->getScale() };
						InContext.Expect(Shown < 140.0f, "a long caption stays near max_width, not its natural length");
						InContext.Expect(Long->getScale() >= 0.6f - 0.001f, "it never shrinks below min_scale");
						InContext.Expect(Long->getString().size() > 3 && Long->getString().substr(Long->getString().size() - 3) == "...", "and is cut with an ellipsis");
						InContext.Expect(Node->FindWidget("caption")->GetText("text") == Long->getString(), "GetText returns what is shown"); });


	InSuite.Add("UiWidget: visible, rotation, scale and z come from the widget file", [](TestContext& InContext)
		{
						const std::string Text{ R"({"layout": "anchor", "size": [100, 100], "children": [{"id": "a", "type": "rect", "size": [10, 10], "fill": "button", "rotation": 45, "scale": 2, "z": 3}, {"id": "b", "type": "rect", "size": [10, 10], "visible": false}]})" };
						const auto Node{ JsonConfigNode::Parse(Text, "state test") };
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def{ viewmodel::WidgetDef::FromConfig(*Node, "t", Missing) };
						auto* const Widget = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Widget != nullptr, "created");
						if (!Widget)
						{
							return;
						}
						InContext.ExpectNear(Widget->FindPart("a")->getRotation(), 45.0f, 0.001f, "rotation");
						InContext.ExpectNear(Widget->FindPart("a")->getScale(), 2.0f, 0.001f, "scale");
						InContext.Expect(Widget->FindPart("a")->getLocalZOrder() > Widget->FindPart("b")->getLocalZOrder(), "z lifts a child above its siblings");
						InContext.Expect(!Widget->FindPart("b")->isVisible(), "a hidden child");
						InContext.Expect(Def.ToConfig().Get("children").GetArray()[0].Get("rotation").AsInt() == 45, "all of it is saved"); });


	InSuite.Add("BarMeter: the first value jumps, a rise eases, a drop leaves a trail that drains after its delay", [](TestContext& InContext)
		{
						model::BarMeter Meter(1.0f, 0.5f, model::Easing::Linear);
						Meter.SetTarget(1.0f);
						InContext.ExpectNear(Meter.GetShown(), 1.0f, 0.001f, "first value at once");
						Meter.SetTarget(0.5f);
						InContext.ExpectNear(Meter.GetShown(), 1.0f, 0.001f, "a drop does not jump");
						Meter.Advance(0.25f);
						InContext.ExpectNear(Meter.GetShown(), 0.75f, 0.001f, "half way after half the time (0.5 of a full bar)");
						InContext.ExpectNear(Meter.GetTrail(), 1.0f, 0.001f, "the trail waits");
						Meter.Advance(0.25f);
						InContext.ExpectNear(Meter.GetShown(), 0.5f, 0.001f, "arrived");
						Meter.Advance(1.0f);
						InContext.Expect(Meter.IsSettled() && Meter.GetTrail() == 0.5f, "the trail drained");
						model::BarMeter Eased(1.0f, 0.0f, model::Easing::In);
						Eased.SetTarget(0.0f);
						Eased.SetTarget(1.0f);
						Eased.Advance(0.5f);
						InContext.Expect(Eased.GetShown() < 0.5f, "an ease-in is slower than linear at first"); });


	InSuite.Add("Animation: easing ends are fixed, sequence steps follow each other, loop and ping-pong repeat, from falls back to the previous end", [](TestContext& InContext)
		{
						InContext.ExpectNear(model::ApplyEasing(model::Easing::BackOut, 0.0f), 0.0f, 0.001f, "easing starts at 0");
						InContext.ExpectNear(model::ApplyEasing(model::Easing::BounceOut, 1.0f), 1.0f, 0.001f, "and ends at 1");
						InContext.Expect(model::ApplyEasing(model::Easing::BackOut, 0.7f) > 1.0f, "back overshoots");
						const auto Node{ JsonConfigNode::Parse(R"({"sequence": true, "steps": [{"property": "move_x", "to": 10, "duration": 1}, {"property": "move_x", "to": 0, "duration": 1}, {"property": "alpha", "from": 0.5, "to": 1, "duration": 1}]})", "anim test") };
						TArray<std::string> Missing;
						const model::AnimationDef Def{ model::AnimationDef::FromConfig(*Node, "t", Missing) };
						InContext.Expect(Def.Steps.Size() == 3 && Missing.IsEmpty(), "three steps read");
						model::AnimationPlayer Player(Def);
						InContext.ExpectNear(Player.GetTotalTime(), 3.0f, 0.001f, "sequence length is the sum");
						Player.Advance(1.0f);
						InContext.ExpectNear(Player.Sample().MoveX, 10.0f, 0.001f, "first step done");
						Player.Advance(0.5f);
						InContext.ExpectNear(Player.Sample().MoveX, 5.0f, 0.001f, "second step starts from the first end value");
						InContext.ExpectNear(Player.Sample().Alpha, 1.0f, 0.001f, "a step that has not started changes nothing");
						Player.Advance(5.0f);
						InContext.Expect(Player.IsFinished(), "finished");
						InContext.ExpectNear(Player.Sample().Alpha, 1.0f, 0.001f, "final alpha");
						const auto Loop{ JsonConfigNode::Parse(R"({"loop": true, "ping_pong": true, "steps": [{"property": "scale", "from": 1, "to": 2, "duration": 1}]})", "loop test") };
						model::AnimationPlayer Looping(model::AnimationDef::FromConfig(*Loop, "l", Missing));
						Looping.Advance(1.5f);
						InContext.ExpectNear(Looping.Sample().ScaleX, 1.5f, 0.001f, "forward");
						Looping.Advance(1.0f);
						InContext.ExpectNear(Looping.Sample().ScaleX, 1.5f, 0.001f, "and back");
						InContext.Expect(!Looping.IsFinished(), "a loop never finishes"); });

	InSuite.Add("UiWidget: an animation file drives a child, and hover keys swap its look", [](TestContext& InContext)
		{
						const std::string Text{ R"({"layout": "anchor", "size": [100, 100], "children": [{"id": "a", "type": "rect", "size": [10, 10], "fill": "button", "hover_fill": "selection", "animation": "pop_in"}]})" };
						const auto Node{ JsonConfigNode::Parse(Text, "anim widget") };
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def{ viewmodel::WidgetDef::FromConfig(*Node, "t", Missing) };
						InContext.Expect(Def.Children[0].Animation == "pop_in" && Def.Children[0].HoverFill.IsSet(), "keys read");
						auto* const Widget = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Widget != nullptr && Widget->IsHoverable(), "hover keys make it hoverable");
						if (!Widget)
						{
							return;
						}
						const float Start{ Widget->FindPart("a")->getScale() };
						Widget->update(1.0f);
						InContext.Expect(Widget->FindPart("a")->getScale() > Start, "the pop-in grows the child");
						Widget->SetHovered(true);
						InContext.Expect(Widget->IsHovered(), "hovered");
						InContext.Expect(Def.ToConfig().Get("children").GetArray()[0].Has("hover_fill"), "hover keys are saved"); });

	InSuite.Add("UiWidget: a label with {icon:frame} becomes text and icon pieces, and goes back to one label for a plain text", [](TestContext& InContext)
		{
						const std::string Text{ R"({"layout": "row", "children": [{"id": "price", "type": "label", "font_size": 20, "text": "Cost {icon:weapon_cannon} 5"}]})" };
						const auto Node{ JsonConfigNode::Parse(Text, "rich test") };
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def{ viewmodel::WidgetDef::FromConfig(*Node, "t", Missing) };
						auto* const Widget = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Widget != nullptr, "created");
						if (!Widget)
						{
							return;
						}
						InContext.Expect(Widget->FindWidget("price") != nullptr, "the markup makes a row of pieces");
						InContext.Expect(Widget->GetText("price") == "Cost {icon:weapon_cannon} 5", "the text keeps its markup");
						const float RichWidth{ Widget->getContentSize().width };
						Widget->SetText("price", "Cost");
						InContext.Expect(Widget->FindWidget("price") == nullptr && Widget->GetText("price") == "Cost", "a plain text is one label again");
						Widget->SetText("price", "{icon:weapon_cannon}");
						InContext.Expect(Widget->FindWidget("price") != nullptr && Widget->getContentSize().width < RichWidth, "and back to pieces"); });


	InSuite.Add("WidgetEditorScene: every view opens, also one after another in the same scene", [](TestContext& InContext)
		{
						auto* const Scene = static_cast<view::cocos::WidgetEditorScene*>(view::cocos::WidgetEditorScene::CreateScene());
						for (const config_refs::GroupEntry& Entry : config_refs::ListGroupEntries(ids::config_groups::Views))
						{
							InContext.Expect(Scene->ShowView(Entry.Id.substr(ids::config_groups::Views.size())), Entry.Id + ": opens");
						} });

	InSuite.Add("WidgetEditorScene: opens on the first widget file", [](TestContext& InContext)
		{ InContext.Expect(view::cocos::WidgetEditorScene::CreateScene() != nullptr, "the scene is built with its preview and panels"); });

	InSuite.Add("UiWidget: reloading the widget files keeps a live widget working", [](TestContext& InContext)
		{
						auto* const Widget = view::cocos::WidgetFactory::Create(ids::widgets::KeycapText);
						InContext.Expect(Widget != nullptr, "created");
						if (!Widget)
						{
							return;
						}
						Widget->SetText("text", "Ctrl");
						GameContext::Get<UiStyle>().ReloadWidgets();
						view::cocos::LayoutWidget::ReloadAll();
						InContext.Expect(Widget->GetText("text") == "Ctrl", "the text set by code survives the rebuild"); });

	InSuite.Add("UiWidget: a bar jumps to its first value, then eases, and a drop leaves a trail that drains after a delay", [](TestContext& InContext)
		{
						auto* const Bar = view::cocos::WidgetFactory::Create(ids::widgets::HudHealthBar);
						InContext.Expect(Bar != nullptr, "the health bar widget file is registered");
						if (!Bar)
						{
							return;
						}
						Bar->SetPartFraction("bar", 1.0f);
						InContext.ExpectNear(Bar->GetPartShownFraction("bar"), 1.0f, 0.001f, "the first value shows at once");
						Bar->SetPartFraction("bar", 0.4f);
						InContext.ExpectNear(Bar->GetPartShownFraction("bar"), 1.0f, 0.001f, "a drop does not jump");
						Bar->update(0.3f);
						const float Halfway{ Bar->GetPartShownFraction("bar") };
						InContext.Expect(Halfway < 1.0f && Halfway > 0.4f, "it eases towards the new value");
						Bar->update(1.0f);
						InContext.ExpectNear(Bar->GetPartShownFraction("bar"), 0.4f, 0.001f, "and arrives");
						Bar->SetPartFraction("bar", 0.8f);
						Bar->update(2.0f);
						InContext.ExpectNear(Bar->GetPartShownFraction("bar"), 0.8f, 0.001f, "a rise eases up as well"); });

	InSuite.Add("UiWidget: the switch bar centres a ring and a keycap as one group in a fixed bar", [](TestContext& InContext)
		{
						auto* const Bar = view::cocos::WidgetFactory::Create(ids::widgets::SwitchBar);
						InContext.Expect(Bar != nullptr, "the switch bar widget file is registered");
						if (!Bar)
						{
							return;
						}
						auto* const Key = Bar->FindWidget("key");
						InContext.Expect(Key != nullptr, "the keycap is a child widget");
						InContext.ExpectNear(Bar->getContentSize().width, 72.0f, 0.001f, "the bar keeps its fixed width");
						if (Key)
						{
							Key->SetText("text", "Left Shift Key");
							InContext.ExpectNear(Bar->getContentSize().width, 72.0f, 0.001f, "a long key name does not change the bar");
							InContext.ExpectNear(Key->getContentSize().width, 36.0f, 0.001f, "nor the keycap");
						} });
}

} // namespace game::tests
