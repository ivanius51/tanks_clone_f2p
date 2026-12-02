#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/WidgetLayoutTests.h"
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
void AddWidgetLayoutTests(TestSuite& InSuite)
{
	InSuite.Add("WidgetLayout: a row centres its children as one group with a fixed gap", [](TestContext& InContext)
		{
						model::LayoutRules Rules;
						Rules.Kind = model::LayoutKind::Row;
						Rules.Gap = 10.0f;
						Rules.Padding = model::Vec2f(5.0f, 2.0f);
						TArray<model::LayoutChild> Items(2);
						Items[0].Size = model::Vec2f(20.0f, 10.0f);
						Items[1].Size = model::Vec2f(30.0f, 16.0f);
						const model::Vec2f Size = model::widget_layout::Arrange(Rules, Items);
						InContext.Expect(Size.IsNear(model::Vec2f(70.0f, 20.0f), 0.001f), "the size is the content plus padding");
						InContext.ExpectNear(Items[0].Position.X, -20.0f, 0.001f, "first child, group centred");
						InContext.ExpectNear(Items[1].Position.X, 15.0f, 0.001f, "second child after the gap");
						InContext.ExpectNear(Items[0].Position.Y, 0.0f, 0.001f, "centred across");

						Rules.FixedSize = model::Vec2f(200.0f, 0.0f);
						Rules.MainAlign = model::LayoutAlign::Start;
						Rules.CrossAlign = model::LayoutAlign::Start;
						const model::Vec2f Wide = model::widget_layout::Arrange(Rules, Items);
						InContext.ExpectNear(Wide.X, 200.0f, 0.001f, "a fixed width stays");
						InContext.ExpectNear(Items[0].Position.X, -100.0f + 5.0f + 10.0f, 0.001f, "start: the fixed distance to the left border");
						InContext.ExpectNear(Items[0].Position.Y, 8.0f - 5.0f, 0.001f, "start: the top edges line up");

						Rules.MainAlign = model::LayoutAlign::End;
						model::widget_layout::Arrange(Rules, Items);
						InContext.ExpectNear(Items[1].Position.X, 100.0f - 5.0f - 15.0f, 0.001f, "end: the fixed distance to the right border"); });

	InSuite.Add("WidgetLayout: a column stacks downwards, an anchor pins to a border, a fill child takes the inner size", [](TestContext& InContext)
		{
						model::LayoutRules Column;
						Column.Kind = model::LayoutKind::Column;
						Column.Gap = 4.0f;
						TArray<model::LayoutChild> Items(2);
						Items[0].Size = model::Vec2f(40.0f, 10.0f);
						Items[1].Size = model::Vec2f(20.0f, 20.0f);
						const model::Vec2f Size = model::widget_layout::Arrange(Column, Items);
						InContext.Expect(Size.IsNear(model::Vec2f(40.0f, 34.0f), 0.001f), "column size");
						InContext.ExpectNear(Items[0].Position.Y, 12.0f, 0.001f, "the first child is on top");
						InContext.ExpectNear(Items[1].Position.Y, -7.0f, 0.001f, "the second child is below the gap");

						model::LayoutRules Pin;
						Pin.Kind = model::LayoutKind::Anchor;
						Pin.FixedSize = model::Vec2f(100.0f, 60.0f);
						Pin.Padding = model::Vec2f(4.0f, 4.0f);
						TArray<model::LayoutChild> Pins(2);
						Pins[0].Size = model::Vec2f(20.0f, 10.0f);
						Pins[0].Anchor = model::Vec2f(1.0f, 1.0f);
						Pins[0].Offset = model::Vec2f(-3.0f, -3.0f);
						Pins[1].Size = model::Vec2f(10.0f, 10.0f);
						Pins[1].Anchor = model::Vec2f(0.0f, 0.5f);
						model::widget_layout::Arrange(Pin, Pins);
						InContext.ExpectNear(Pins[0].Position.X, 50.0f - 4.0f - 10.0f - 3.0f, 0.001f, "top right: a fixed distance from the right border");
						InContext.ExpectNear(Pins[0].Position.Y, 30.0f - 4.0f - 5.0f - 3.0f, 0.001f, "top right: a fixed distance from the top border");
						InContext.ExpectNear(Pins[1].Position.X, -50.0f + 4.0f + 5.0f, 0.001f, "left middle: touches the padded left border");
						InContext.ExpectNear(Pins[1].Position.Y, 0.0f, 0.001f, "left middle: centred up and down");

						model::LayoutRules Stack;
						Stack.Padding = model::Vec2f(3.0f, 2.0f);
						TArray<model::LayoutChild> Layers(2);
						Layers[0].bFill = true;
						Layers[1].Size = model::Vec2f(30.0f, 10.0f);
						const model::Vec2f StackSize = model::widget_layout::Arrange(Stack, Layers);
						InContext.Expect(StackSize.IsNear(model::Vec2f(36.0f, 14.0f), 0.001f), "a fill child does not count when measuring");
						InContext.Expect(Layers[0].Size.IsNear(model::Vec2f(36.0f, 14.0f), 0.001f), "the fill child covers the whole widget, padding included"); });

	InSuite.Add("WidgetLayout: a child aligns itself on the cross axis and fill_x/fill_y stretch it in an anchor container", [](TestContext& InContext)
		{
						model::LayoutRules Column;
						Column.Kind = model::LayoutKind::Column;
						Column.FixedSize = model::Vec2f(100.0f, 0.0f);
						TArray<model::LayoutChild> Items(3);
						for (model::LayoutChild& Item : Items)
						{
							Item.Size = model::Vec2f(20.0f, 10.0f);
						}
						Items[1].bHasAlign = true;
						Items[1].Align = model::LayoutAlign::Start;
						Items[2].bHasAlign = true;
						Items[2].Align = model::LayoutAlign::End;
						model::widget_layout::Arrange(Column, Items);
						InContext.ExpectNear(Items[0].Position.X, 0.0f, 0.001f, "no own align: the container's cross align (centre)");
						InContext.ExpectNear(Items[1].Position.X, -40.0f, 0.001f, "own start: at the left border");
						InContext.ExpectNear(Items[2].Position.X, 40.0f, 0.001f, "own end: at the right border");

						model::LayoutRules Pin;
						Pin.Kind = model::LayoutKind::Anchor;
						Pin.FixedSize = model::Vec2f(200.0f, 100.0f);
						TArray<model::LayoutChild> Pins(1);
						Pins[0].Size = model::Vec2f(10.0f, 30.0f);
						Pins[0].Anchor = model::Vec2f(0.5f, 0.0f);
						Pins[0].bFillX = true;
						model::widget_layout::Arrange(Pin, Pins);
						InContext.ExpectNear(Pins[0].Size.X, 200.0f, 0.001f, "fill_x takes the whole width");
						InContext.ExpectNear(Pins[0].Size.Y, 30.0f, 0.001f, "the height stays");
						InContext.ExpectNear(Pins[0].Position.Y, -50.0f + 15.0f, 0.001f, "still pinned to the bottom"); });

	InSuite.Add("Gradient: stops are spread evenly, sampling blends between them and clamps outside", [](TestContext& InContext)
		{
						model::Gradient Gradient;
						InContext.Expect(!Gradient.IsSet(), "no stops: not a gradient");
						Gradient.AddStop(model::Color(0, 0, 0));
						Gradient.AddStop(model::Color(100, 200, 50));
						Gradient.AddStop(model::Color(200, 0, 250, 0));
						InContext.Expect(Gradient.IsSet(), "three stops");
						InContext.Expect(Gradient.Sample(0.0f) == model::Color(0, 0, 0), "first stop at 0");
						InContext.Expect(Gradient.Sample(0.5f) == model::Color(100, 200, 50), "middle stop at 0.5");
						InContext.Expect(Gradient.Sample(0.25f) == model::Color(50, 100, 25), "halfway to the middle stop");
						InContext.Expect(Gradient.Sample(1.0f) == model::Color(200, 0, 250, 0), "last stop at 1, alpha blended");
						InContext.Expect(Gradient.Sample(-3.0f) == Gradient.Sample(0.0f) && Gradient.Sample(9.0f) == Gradient.Sample(1.0f), "clamped");
						InContext.Expect(Gradient.Scaled(0.5f).Sample(0.5f) == model::Color(50, 100, 25), "scaling darkens every stop");
						for (int Extra = 0; Extra < 4; ++Extra)
						{
							Gradient.AddStop(model::Color());
						}
						InContext.Expect(Gradient.Count == model::MaxGradientStops, "no more than five stops");
						InContext.Expect(model::FlatGradient(model::Color(9, 8, 7)).Sample(0.3f) == model::Color(9, 8, 7), "a flat gradient is one color"); });

	InSuite.Add("WidgetLayout: content that does not fit shrinks by a bounded factor", [](TestContext& InContext)
		{
						InContext.ExpectNear(model::widget_layout::FitFactor(100.0f, 20.0f, 60.0f, 0.5f), 1.0f, 0.001f, "fits: unchanged");
						InContext.ExpectNear(model::widget_layout::FitFactor(100.0f, 20.0f, 160.0f, 0.5f), 0.5f, 0.001f, "exactly half");
						InContext.ExpectNear(model::widget_layout::FitFactor(100.0f, 20.0f, 800.0f, 0.5f), 0.5f, 0.001f, "never below the minimum");
						InContext.ExpectNear(model::widget_layout::FitFactor(100.0f, 20.0f, 0.0f, 0.5f), 1.0f, 0.001f, "nothing to shrink"); });

	InSuite.Add("WidgetLayout: a grid fills equal cells in rows, a grow child takes the leftover room, a stretch child fills the cross axis", [](TestContext& InContext)
		{
						model::LayoutRules Grid;
						Grid.Kind = model::LayoutKind::Grid;
						Grid.Columns = 3;
						Grid.Gap = 4.0f;
						TArray<model::LayoutChild> Cells(5);
						for (model::LayoutChild& Cell : Cells)
						{
							Cell.Size = model::Vec2f(10.0f, 20.0f);
						}
						Cells[4].bHidden = true;
						const model::Vec2f GridSize = model::widget_layout::Arrange(Grid, Cells);
						InContext.Expect(GridSize.IsNear(model::Vec2f(38.0f, 44.0f), 0.001f), "3 columns, 2 rows (a hidden cell takes no room)");
						InContext.Expect(Cells[0].Position.IsNear(model::Vec2f(-14.0f, 12.0f), 0.001f) && Cells[2].Position.IsNear(model::Vec2f(14.0f, 12.0f), 0.001f), "the first row runs left to right from the top");
						InContext.Expect(Cells[3].Position.IsNear(model::Vec2f(-14.0f, -12.0f), 0.001f), "the next row starts at the left below");

						model::LayoutRules Header;
						Header.Kind = model::LayoutKind::Row;
						Header.FixedSize = model::Vec2f(200.0f, 30.0f);
						Header.MainAlign = model::LayoutAlign::Start;
						TArray<model::LayoutChild> Items(2);
						Items[0].Size = model::Vec2f(20.0f, 10.0f);
						Items[0].Grow = 1.0f;
						Items[0].bStretch = true;
						Items[1].Size = model::Vec2f(24.0f, 24.0f);
						model::widget_layout::Arrange(Header, Items);
						InContext.ExpectNear(Items[0].Size.X, 200.0f - 24.0f, 0.001f, "a grow child takes the room its sibling leaves");
						InContext.ExpectNear(Items[0].Size.Y, 30.0f, 0.001f, "a stretch child takes the cross size");
						InContext.ExpectNear(Items[1].Position.X, 100.0f - 12.0f, 0.001f, "so the next sibling sits at the far end"); });

	InSuite.Add("WidgetLayout: a grid with columns 0 fits as many columns as its width holds; equal children share a row", [](TestContext& InContext)
		{
						model::LayoutRules Grid;
						Grid.Kind = model::LayoutKind::Grid;
						Grid.Columns = 0;
						Grid.Gap = 4.0f;
						Grid.FixedSize = model::Vec2f(100.0f, 0.0f);
						TArray<model::LayoutChild> Cells(7);
						for (model::LayoutChild& Cell : Cells)
						{
							Cell.Size = model::Vec2f(20.0f, 20.0f);
						}
						const model::Vec2f GridSize = model::widget_layout::Arrange(Grid, Cells);
						InContext.ExpectNear(GridSize.Y, 44.0f, 0.001f, "seven cells of 20 + 4 in 100 wide make 4 columns and 2 rows");
						InContext.Expect(Cells[3].Position.Y == Cells[0].Position.Y && Cells[4].Position.Y < Cells[0].Position.Y, "the fifth cell starts the second row");
						Grid.FixedSize = model::Vec2f(0.0f, 0.0f);
						TArray<model::LayoutChild> Loose(3);
						for (model::LayoutChild& Cell : Loose)
						{
							Cell.Size = model::Vec2f(20.0f, 20.0f);
						}
						InContext.ExpectNear(model::widget_layout::Arrange(Grid, Loose).Y, 20.0f + 4.0f + 20.0f + 4.0f + 20.0f, 0.001f, "without a width there is one column");

						model::LayoutRules Row;
						Row.Kind = model::LayoutKind::Row;
						Row.FixedSize = model::Vec2f(100.0f, 20.0f);
						Row.Gap = 10.0f;
						Row.bEqualChildren = true;
						TArray<model::LayoutChild> Pair(2);
						Pair[0].Size = model::Vec2f(10.0f, 10.0f);
						Pair[1].Size = model::Vec2f(60.0f, 10.0f);
						model::widget_layout::Arrange(Row, Pair);
						InContext.ExpectNear(Pair[0].Size.X, 45.0f, 0.001f, "two equal children split the width after the gap");
						InContext.ExpectNear(Pair[1].Size.X, 45.0f, 0.001f, "whatever their own width"); });

	InSuite.Add("UiWidget: show_if flags, repeated list items, texts of inner widgets and click handlers", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({"layout":"column","gap":4,"main_align":"start","cross_align":"start","children":[
				{"id":"list","type":"widget","widget":"editor_list","item":"list_item","stretch":true},
				{"id":"plain","type":"widget","widget":"editor_list","stretch":true},
				{"id":"extra","type":"widget","widget":"editor_button","show_if":"more","text_keys":{"text":"EDITOR_SAVE"}},
				{"id":"lit","type":"widget","widget":"editor_button","texts":{"text":"Hello"}}]})", "test");
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def = viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing);
						InContext.Expect(Missing.IsEmpty() && Def.Children[0].Item == "list_item" && Def.Children[2].ShowIf == "more", "show_if and item are read");
						InContext.Expect(Def.Children[3].SubTexts.Size() == 1 && Def.Children[2].SubTextKeys.Size() == 1, "texts and text_keys are read");
						const model::JsonValue Saved = Def.ToConfig();
						bool bParsed = false;
						const auto Again = JsonConfigNode::Parse(Saved.ToString(), "again", &bParsed);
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
						const float WithExtra = Panel->getContentSize().height;
						Panel->SetFlag("more", false);
						InContext.Expect(!Panel->FindWidget("extra")->isVisible() && Panel->getContentSize().height < WithExtra, "a false flag hides the child and its room");
						Panel->SetFlag("more", true);
						InContext.Expect(Panel->FindWidget("extra")->isVisible() && Panel->getContentSize().height == WithExtra, "a true flag shows it again");

						const float Empty = Panel->getContentSize().height;
						const TArray<view::cocos::LayoutWidget*> Rows = Panel->SetListCount("list", 3);
						InContext.ExpectEqual(Rows.Size(), static_cast<std::size_t>(3), "the list holds the asked number of items");
						InContext.Expect(Panel->getContentSize().height > Empty, "and grows with them");
						InContext.Expect(!Rows.IsEmpty() && std::abs(Rows[0]->getContentSize().width - 200.0f) < 0.5f, "list items stretch over the width");
						InContext.ExpectEqual(Panel->SetListCount("list", 1).Size(), static_cast<std::size_t>(1), "asking again replaces the items");
						InContext.Expect(Panel->SetListCount("plain", 2).IsEmpty(), "a child without an item widget is no list");

						int Clicks = 0;
						Panel->BindClick("lit", [&Clicks]() { ++Clicks; });
						view::cocos::LayoutWidget* const Lit = Panel->FindWidgetPath("lit");
						InContext.Expect(Lit->HasClickHandler() && Lit->Click() && Clicks == 1, "a bound handler runs on a click");
						Lit->SetEnabled(false);
						InContext.Expect(!Lit->Click() && Clicks == 1 && !Lit->IsEnabled(), "a disabled widget ignores it"); });

	InSuite.Add("UiWidget: clip, touchable and per-axis scale are read and saved; a slider follows its value", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({"layout":"stack","clip":true,"touchable":false,"children":[{"id":"a","type":"spacer","scale_x":2,"scale_y":0.5}]})", "test");
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def = viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing);
						InContext.Expect(Def.bClip && !Def.bTouchable && Def.Children[0].ScaleX == 2.0f && Def.Children[0].ScaleY == 0.5f, "the keys are read");
						const model::JsonValue Saved = Def.ToConfig();
						bool bParsed = false;
						const auto Again = JsonConfigNode::Parse(Saved.ToString(), "again", &bParsed);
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
						const float LowKnob = Slider->FindPart("knob")->getPositionX();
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

	InSuite.Add("WidgetDef: a widget file is read into rules, children and colors", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({"layout":"row","gap":6,"padding":[4,2],"size":[0,24],"main_align":"start","on_click":"cmd.go",
				"children":[{"type":"icon","id":"image","frame":"x","size":[18,18]},
				{"type":"rect","fill_parent":true,"fill":[1,2,3,200],"border":"accent","border_width":2},{"type":"label","id":"text","text_color":"good","shrink":true},{"type":"bogus"}]})", "test");
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def = viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing);
						InContext.Expect(Def.Rules.Kind == model::LayoutKind::Row && Def.Rules.MainAlign == model::LayoutAlign::Start, "layout and alignment by name");
						InContext.Expect(Def.Rules.Padding.IsNear(model::Vec2f(4.0f, 2.0f), 0.001f) && Def.Rules.FixedSize.IsNear(model::Vec2f(0.0f, 24.0f), 0.001f), "padding and size");
						InContext.Expect(Def.OnClick == "cmd.go" && Def.Children.Size() == 4, "command and children");
						InContext.Expect(Def.Children[1].FillColor.bLiteral && Def.Children[1].FillColor.Literal == model::Color(1, 2, 3, 200), "a color as numbers");
						InContext.Expect(Def.Children[1].BorderColor.Name == "accent" && Def.Children[1].bFill, "a color by name; fill_parent");
						InContext.Expect(Def.Children[2].bShrinkToFit && Def.Children[2].TextColor.Name == "good", "shrink and text color");
						InContext.Expect(Missing.Size() == 1 && Missing[0] == "demo.children[3].type", "an unknown part type is recorded with its path");
						const viewmodel::WidgetColors Colors;
						InContext.Expect(Colors.Find("button_border") && !Colors.Find("nope"), "shared colors are found by name"); });

	InSuite.Add("LayoutWidget: widget files load, and the layout follows the text", [](TestContext& InContext)
		{
						const UiStyle& Style = GameContext::Get<UiStyle>();
						InContext.Expect(Style.FindWidget(ids::widgets::Keycap) && Style.FindWidget(ids::widgets::Button) && Style.FindWidget(ids::widgets::Icon), "the shipped widget files are registered");

						auto* const Short = view::cocos::WidgetFactory::CreateKeycap("W");
						auto* const Long = view::cocos::WidgetFactory::CreateKeycap("Left Shift Key");
						InContext.Expect(Short && Long, "keycaps are created");
						if (Short && Long)
						{
							InContext.ExpectNear(Short->getContentSize().width, Long->getContentSize().width, 0.001f, "a keycap keeps its width for any key name");
							InContext.Expect(Long->FindLabel("text")->getScale() < 1.0f && Short->FindLabel("text")->getScale() == 1.0f, "only the long name shrinks");
						}

						const auto Root = JsonConfigNode::Parse(R"({"layout":"row","gap":8,"padding":[10,4],"children":[
				{"id":"gap","type":"spacer","size":[20,20]},{"id":"text","type":"label","text":"A","font_size":20}]})", "test");
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def = viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing);
						auto* const Wide = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Wide != nullptr && Missing.IsEmpty(), "an inline widget is built");
						if (Wide)
						{
							const float Before = Wide->getContentSize().width;
							const float GapBefore = Wide->FindPart("gap")->getPositionX();
							Wide->SetText("text", "A much longer caption");
							InContext.Expect(Wide->getContentSize().width > Before + 20.0f, "a longer text makes the widget wider");
							InContext.Expect(Wide->FindPart("gap")->getPositionX() < GapBefore - 10.0f, "and the children are placed again, as one centred group");
							const cocos2d::Label* const Text = Wide->FindLabel("text");
							InContext.ExpectNear(Text->getPositionX() + Text->getContentSize().width / 2, Wide->getContentSize().width / 2 - 10.0f, 0.01f, "the text ends at the right padding");
						} });

	InSuite.Add("UiWidget: a hidden child takes no room, an appended node is measured, a wrapping label follows the width", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({"layout":"column","gap":10,"size":[200,0],"padding":[10,10],"children":[
				{"id":"head","type":"spacer","size":[10,20]},{"id":"note","type":"label","font_size":16,"wrap":true,"text":"one two three four five six seven eight nine ten eleven twelve thirteen"},
				{"id":"tail","type":"spacer","size":[10,30]}]})", "test");
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def = viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing);
						auto* const Panel = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Panel != nullptr && Missing.IsEmpty(), "the widget is built");
						if (!Panel)
						{
							return;
						}
						const float WithNote = Panel->getContentSize().height;
						InContext.Expect(Panel->FindLabel("note")->getContentSize().width <= 180.0f + 0.5f, "a wrapping label stays inside the inner width");
						Panel->SetPartVisible("note", false);
						const float Without = Panel->getContentSize().height;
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
							const float HeaderHalf = Header->getContentSize().width / 2.0f;
							InContext.ExpectNear(Handle->getPositionX(), HeaderHalf - Handle->getContentSize().width / 2.0f, 0.5f, "the handle sits at the right end of the header");
							InContext.Expect(Header->getContentSize().width > 230.0f && Header->getContentSize().width < 300.0f, "and the header stretches over the dock width");
						}
						auto* const Tab = view::cocos::WidgetFactory::Create(ids::widgets::Tab);
						InContext.Expect(Tab != nullptr, "the tab widget file is registered");
						if (Tab)
						{
							Tab->SetText("text", "Library");
							const float Width = Tab->getContentSize().width;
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
							const float Tile = view::cocos::WidgetFactory::Create(ids::widgets::Tile)->getContentSize().width;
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
						const float ShortWidth = Node->FindWidget("caption")->FindLabel("text")->getContentSize().width * Node->FindWidget("caption")->FindLabel("text")->getScale();
						InContext.Expect(ShortWidth > 0.0f && Node->FindWidget("caption")->FindLabel("text")->getScale() == 1.0f, "a short caption keeps its size");
						Node->FindWidget("caption")->SetText("text", "An extremely long upgrade name that cannot possibly fit in the node");
						const cocos2d::Label* const Long = Node->FindWidget("caption")->FindLabel("text");
						const float Shown = Long->getContentSize().width * Long->getScale();
						InContext.Expect(Shown < 140.0f, "a long caption stays near max_width, not its natural length");
						InContext.Expect(Long->getScale() >= 0.6f - 0.001f, "it never shrinks below min_scale");
						InContext.Expect(Long->getString().size() > 3 && Long->getString().substr(Long->getString().size() - 3) == "...", "and is cut with an ellipsis");
						InContext.Expect(Node->FindWidget("caption")->GetText("text") == Long->getString(), "GetText returns what is shown"); });

	InSuite.Add("UiWidget: every widget file survives a save: ToConfig, text, parse and read again gives the same widget", [](TestContext& InContext)
		{
						const ConfigReader& Reader = GameContext::Get<ConfigReader>();
						size_t Checked = 0;
						for (const FPersistentString WidgetId : Reader.GetConfigIds("configs/ui/widgets/"))
						{
							const std::string Path{ WidgetId.View() };
							TArray<std::string> Missing;
							const viewmodel::WidgetDef First = viewmodel::WidgetDef::FromConfig(Reader.GetConfig(Path), Path, Missing);
							const model::JsonValue Saved = First.ToConfig();
							bool bParsed = false;
							const auto Again = JsonConfigNode::Parse(Saved.ToString(), Path, &bParsed);
							InContext.Expect(bParsed, Path + ": the saved text parses");
							if (!bParsed)
							{
								continue;
							}
							const viewmodel::WidgetDef Second = viewmodel::WidgetDef::FromConfig(*Again, Path, Missing);
							InContext.Expect(Second.ToConfig() == Saved, Path + ": nothing is lost or changed by a save");
							InContext.Expect(Second.Children.Size() == First.Children.Size(), Path + ": same children");
							++Checked;
						}
						InContext.Expect(Checked > 20, "the widget files were found"); });

	InSuite.Add("UiWidget: a variant overrides layout keys and named children; the base and the variants block are kept", [](TestContext& InContext)
		{
						const std::string Text = R"({"layout": "row", "gap": 10, "children": [{"id": "icon", "type": "icon", "size": [40, 40]}, {"id": "name", "type": "label", "font_size": 20}], "variants": {"compact": {"gap": 2, "children": {"icon": {"size": [20, 20]}, "name": {"visible": false}}}}})";
						const auto Node = JsonConfigNode::Parse(Text, "variant test");
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Base = viewmodel::WidgetDef::FromConfig(*Node, "t", Missing);
						const viewmodel::WidgetDef Compact = viewmodel::WidgetDef::FromConfig(*Node, "t", Missing, "compact");
						const viewmodel::WidgetDef Unknown = viewmodel::WidgetDef::FromConfig(*Node, "t", Missing, "huge");
						InContext.ExpectNear(Base.Rules.Gap, 10.0f, 0.001f, "no variant: the base gap");
						InContext.ExpectNear(Compact.Rules.Gap, 2.0f, 0.001f, "the variant gap");
						InContext.ExpectNear(Compact.Children[0].Size.X, 20.0f, 0.001f, "the variant overrides a child by id");
						InContext.Expect(Base.Children[1].bVisible && !Compact.Children[1].bVisible, "and a child's visibility");
						InContext.ExpectNear(Unknown.Rules.Gap, 10.0f, 0.001f, "an unknown variant changes nothing");
						InContext.Expect(Compact.ToConfig().Get("variants").Has("compact"), "a save keeps the variants block"); });

	InSuite.Add("UiWidget: visible, rotation, scale and z come from the widget file", [](TestContext& InContext)
		{
						const std::string Text = R"({"layout": "anchor", "size": [100, 100], "children": [{"id": "a", "type": "rect", "size": [10, 10], "fill": "button", "rotation": 45, "scale": 2, "z": 3}, {"id": "b", "type": "rect", "size": [10, 10], "visible": false}]})";
						const auto Node = JsonConfigNode::Parse(Text, "state test");
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def = viewmodel::WidgetDef::FromConfig(*Node, "t", Missing);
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

	InSuite.Add("RichText: {icon:name} markers split a text into text and icon runs, broken markers stay text", [](TestContext& InContext)
		{
						const auto Runs = model::SplitIconMarkup("Cost {icon:coin} 5");
						InContext.Expect(Runs.Size() == 3 && !Runs[0].bIcon && Runs[0].Value == "Cost " && Runs[1].bIcon && Runs[1].Value == "coin" && Runs[2].Value == " 5", "text, icon, text");
						InContext.Expect(model::SplitIconMarkup("{icon:a}{icon:b}").Size() == 2, "two icons in a row");
						const auto Broken = model::SplitIconMarkup("a {icon:} b {icon:c");
						InContext.Expect(Broken.Size() == 1 && !Broken[0].bIcon && Broken[0].Value == "a {icon:} b {icon:c", "empty and unfinished markers stay text");
						InContext.Expect(model::SplitIconMarkup("").IsEmpty(), "empty text has no runs"); });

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

	InSuite.Add("HoverBook: the highest layer under the pointer wins, a modal layer hides the rest, inactive entries are skipped", [](TestContext& InContext)
		{
						model::HoverBook Book;
						const int Low = Book.Add(model::RectF(0.0f, 0.0f, 100.0f, 100.0f), 0);
						const int High = Book.Add(model::RectF(20.0f, 20.0f, 30.0f, 30.0f), 5);
						const int Tied = Book.Add(model::RectF(20.0f, 20.0f, 30.0f, 30.0f), 5);
						InContext.Expect(Book.Pick(model::Vec2f(30.0f, 30.0f)) == Tied, "equal layers: the one added last");
						InContext.Expect(Book.Pick(model::Vec2f(80.0f, 80.0f)) == Low, "outside the higher ones");
						InContext.Expect(Book.Pick(model::Vec2f(500.0f, 500.0f)) == model::HoverBook::NoWidget, "nothing there");
						Book.Update(Tied, model::RectF(20.0f, 20.0f, 30.0f, 30.0f), 5, false);
						InContext.Expect(Book.Pick(model::Vec2f(30.0f, 30.0f)) == High, "an inactive entry is skipped");
						Book.SetModalLayer(5);
						InContext.Expect(Book.Pick(model::Vec2f(80.0f, 80.0f)) == model::HoverBook::NoWidget, "below the modal layer nothing hovers");
						Book.Remove(High);
						InContext.Expect(Book.Pick(model::Vec2f(30.0f, 30.0f)) == model::HoverBook::NoWidget, "removed");
						Book.SetModalLayer(0);
						InContext.Expect(Book.MovePointer(model::Vec2f(80.0f, 80.0f)) && Book.GetHovered() == Low, "moving onto an entry reports a change");
						InContext.Expect(!Book.MovePointer(model::Vec2f(81.0f, 80.0f)), "staying on it reports none"); });

	InSuite.Add("Animation: easing ends are fixed, sequence steps follow each other, loop and ping-pong repeat, from falls back to the previous end", [](TestContext& InContext)
		{
						InContext.ExpectNear(model::ApplyEasing(model::Easing::BackOut, 0.0f), 0.0f, 0.001f, "easing starts at 0");
						InContext.ExpectNear(model::ApplyEasing(model::Easing::BounceOut, 1.0f), 1.0f, 0.001f, "and ends at 1");
						InContext.Expect(model::ApplyEasing(model::Easing::BackOut, 0.7f) > 1.0f, "back overshoots");
						const auto Node = JsonConfigNode::Parse(R"({"sequence": true, "steps": [{"property": "move_x", "to": 10, "duration": 1}, {"property": "move_x", "to": 0, "duration": 1}, {"property": "alpha", "from": 0.5, "to": 1, "duration": 1}]})", "anim test");
						TArray<std::string> Missing;
						const model::AnimationDef Def = model::AnimationDef::FromConfig(*Node, "t", Missing);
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
						const auto Loop = JsonConfigNode::Parse(R"({"loop": true, "ping_pong": true, "steps": [{"property": "scale", "from": 1, "to": 2, "duration": 1}]})", "loop test");
						model::AnimationPlayer Looping(model::AnimationDef::FromConfig(*Loop, "l", Missing));
						Looping.Advance(1.5f);
						InContext.ExpectNear(Looping.Sample().ScaleX, 1.5f, 0.001f, "forward");
						Looping.Advance(1.0f);
						InContext.ExpectNear(Looping.Sample().ScaleX, 1.5f, 0.001f, "and back");
						InContext.Expect(!Looping.IsFinished(), "a loop never finishes"); });

	InSuite.Add("UiWidget: an animation file drives a child, and hover keys swap its look", [](TestContext& InContext)
		{
						const std::string Text = R"({"layout": "anchor", "size": [100, 100], "children": [{"id": "a", "type": "rect", "size": [10, 10], "fill": "button", "hover_fill": "selection", "animation": "pop_in"}]})";
						const auto Node = JsonConfigNode::Parse(Text, "anim widget");
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def = viewmodel::WidgetDef::FromConfig(*Node, "t", Missing);
						InContext.Expect(Def.Children[0].Animation == "pop_in" && Def.Children[0].HoverFill.IsSet(), "keys read");
						auto* const Widget = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Widget != nullptr && Widget->IsHoverable(), "hover keys make it hoverable");
						if (!Widget)
						{
							return;
						}
						const float Start = Widget->FindPart("a")->getScale();
						Widget->update(1.0f);
						InContext.Expect(Widget->FindPart("a")->getScale() > Start, "the pop-in grows the child");
						Widget->SetHovered(true);
						InContext.Expect(Widget->IsHovered(), "hovered");
						InContext.Expect(Def.ToConfig().Get("children").GetArray()[0].Has("hover_fill"), "hover keys are saved"); });

	InSuite.Add("UiWidget: a label with {icon:frame} becomes text and icon pieces, and goes back to one label for a plain text", [](TestContext& InContext)
		{
						const std::string Text = R"({"layout": "row", "children": [{"id": "price", "type": "label", "font_size": 20, "text": "Cost {icon:weapon_cannon} 5"}]})";
						const auto Node = JsonConfigNode::Parse(Text, "rich test");
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def = viewmodel::WidgetDef::FromConfig(*Node, "t", Missing);
						auto* const Widget = view::cocos::LayoutWidget::Create(Def);
						InContext.Expect(Widget != nullptr, "created");
						if (!Widget)
						{
							return;
						}
						InContext.Expect(Widget->FindWidget("price") != nullptr, "the markup makes a row of pieces");
						InContext.Expect(Widget->GetText("price") == "Cost {icon:weapon_cannon} 5", "the text keeps its markup");
						const float RichWidth = Widget->getContentSize().width;
						Widget->SetText("price", "Cost");
						InContext.Expect(Widget->FindWidget("price") == nullptr && Widget->GetText("price") == "Cost", "a plain text is one label again");
						Widget->SetText("price", "{icon:weapon_cannon}");
						InContext.Expect(Widget->FindWidget("price") != nullptr && Widget->getContentSize().width < RichWidth, "and back to pieces"); });

	InSuite.Add("WidgetEditSession: numbers step within their range, undo and redo restore them, only fitting numbers apply, dirty follows the saved text", [](TestContext& InContext)
		{
						const auto Node = JsonConfigNode::Parse(R"({"layout": "row", "gap": 4, "children": [{"id": "name", "type": "label", "font_size": 20}, {"id": "box", "type": "rect", "size": [10, 10], "opacity": 1}]})", "edit test");
						TArray<std::string> Missing;
						viewmodel::WidgetEditSession Session(viewmodel::WidgetDef::FromConfig(*Node, "t", Missing));
						using viewmodel::EditProperty;
						InContext.Expect(!Session.IsDirty(), "a fresh session is saved");
						InContext.Expect(Session.IsApplicable(EditProperty::Gap) && !Session.IsApplicable(EditProperty::FontSize), "the widget has gap, no font size");
						Session.Nudge(EditProperty::Gap, 1);
						InContext.ExpectNear(Session.GetValue(EditProperty::Gap), 5.0f, 0.001f, "gap steps up");
						InContext.Expect(Session.IsDirty() && Session.CanUndo(), "dirty with an undo step");
						Session.SelectNext(1);
						InContext.Expect(Session.GetSelectedName() == "name" && Session.IsApplicable(EditProperty::FontSize) && !Session.IsApplicable(EditProperty::Gap), "next selects the first child");
						Session.Nudge(EditProperty::FontSize, -1);
						InContext.ExpectNear(Session.GetValue(EditProperty::FontSize), 19.0f, 0.001f, "font size steps down");
						Session.SelectNext(1);
						InContext.Expect(!Session.IsApplicable(EditProperty::FontSize) && Session.IsApplicable(EditProperty::Radius), "a rect has a radius, no font size");
						Session.Nudge(EditProperty::Opacity, 1);
						InContext.ExpectNear(Session.GetValue(EditProperty::Opacity), 1.0f, 0.001f, "opacity stays within 0..1");
						InContext.Expect(Session.GetDef().ToConfig().Get("gap").AsInt() == 5, "the edit is in the saved text");
						Session.SelectNext(1);
						InContext.Expect(Session.GetSelected() == viewmodel::WidgetEditSession::WidgetSelected, "the selection wraps to the widget");
						Session.Undo();
						InContext.Expect(Session.GetSelected() == 1 || Session.GetSelected() == 0, "undo brings back the selection of the undone edit");
						Session.Select(viewmodel::WidgetEditSession::WidgetSelected);
						InContext.ExpectNear(Session.GetValue(EditProperty::Gap), 5.0f, 0.001f, "undo of the font size leaves the gap edit");
						Session.Undo();
						InContext.ExpectNear(Session.GetValue(EditProperty::Gap), 4.0f, 0.001f, "second undo restores the gap");
						InContext.Expect(!Session.IsDirty(), "back to the saved text");
						Session.Redo();
						InContext.ExpectNear(Session.GetValue(EditProperty::Gap), 5.0f, 0.001f, "redo");
						Session.MarkSaved();
						InContext.Expect(!Session.IsDirty(), "saved"); });

	InSuite.Add("ViewDef: every view file names a widget file, its texts and items", [](TestContext& InContext)
		{
						const auto Entries = config_refs::ListGroupEntries(ids::config_groups::Views);
						InContext.Expect(!Entries.IsEmpty(), "views are registered");
						UiStyle& Style = GameContext::Get<UiStyle>();
						for (const config_refs::GroupEntry& Entry : Entries)
						{
							const viewmodel::ViewDef View = viewmodel::ViewDef::FromConfig(config_refs::GetConfig(model::ResourceId(Entry.Id)), Entry.Id);
							const viewmodel::MenuDef* const Menu = View.Menu.empty() ? nullptr : Style.FindMenu(View.Menu);
							InContext.Expect(View.Menu.empty() || Menu != nullptr, Entry.Id + ": the menu file exists");
							InContext.Expect(Style.FindWidget(Menu ? Menu->Root : View.Root) != nullptr, Entry.Id + ": the root widget exists");
							for (const viewmodel::ViewItemDef& Item : View.Items)
							{
								InContext.Expect(Style.FindWidget(Item.Widget) != nullptr, Entry.Id + ": the item widget exists");
							}
						} });

	InSuite.Add("MenuEditSession: fields cycle, items move, copy and go, undo and redo restore, the saved text reads back the same", [](TestContext& InContext)
		{
						const viewmodel::MenuDef* const Source = GameContext::Get<UiStyle>().FindMenu(ids::menus::Pause);
						InContext.Expect(Source != nullptr, "the pause menu exists");
						if (!Source)
						{
							return;
						}
						viewmodel::MenuEditSession Session(*Source);
						const size_t Count = Source->Items.Size();
						InContext.Expect(!Session.IsDirty(), "starts clean");
						Session.Select(1);
						Session.Cycle(viewmodel::MenuField::When, 1, { "a", "b" });
						InContext.Expect(Session.GetValue(viewmodel::MenuField::When) == "a" && Session.IsDirty(), "a field steps to the first choice");
						Session.Cycle(viewmodel::MenuField::When, -1, { "a", "b" });
						InContext.Expect(Session.GetValue(viewmodel::MenuField::When).empty() && !Session.IsDirty(), "and back to none");
						Session.MoveSelected(-1);
						InContext.Expect(Session.GetSelected() == 0 && Session.GetDef().Items[0].Id == Source->Items[1].Id, "an item moves up");
						Session.DuplicateSelected();
						InContext.Expect(Session.GetDef().Items.Size() == Count + 1 && Session.GetDef().Items[1].Id != Session.GetDef().Items[0].Id, "a copy gets its own id");
						Session.RemoveSelected();
						InContext.Expect(Session.GetDef().Items.Size() == Count, "an item goes");
						Session.ToggleDebug();
						InContext.Expect(Session.IsDebug(), "the debug mark toggles");
						while (Session.CanUndo())
						{
							Session.Undo();
						}
						InContext.Expect(!Session.IsDirty(), "undo restores the file");
						Session.Redo();
						InContext.Expect(Session.CanUndo(), "redo applies the first change again");
						Session.Select(0);
						Session.ToggleDebug();
						const std::string Text = Session.ToText();
						ConfigReader Reader;
						InContext.Expect(Reader.LoadConfigText(Text, "menu"), "the text parses");
						const viewmodel::MenuDef Reread = viewmodel::MenuDef::FromConfig(Reader.GetConfig("menu"), Source->Id);
						InContext.Expect(Reread.Items.Size() == Session.GetDef().Items.Size() && Reread.Items[0].bDebug, "the saved text reads back as the same menu"); });

	InSuite.Add("MenuDef: choice rows have options or a source, stepper rows have limits, and options survive a save", [](TestContext& InContext)
		{
						const viewmodel::MenuDef* const Settings = GameContext::Get<UiStyle>().FindMenu(ids::menus::Settings);
						InContext.Expect(Settings != nullptr, "the options menu exists");
						if (!Settings)
						{
							return;
						}
						for (const viewmodel::MenuItemDef& Item : Settings->Items)
						{
							if (Item.Kind == "choice")
							{
								InContext.Expect(!Item.Options.IsEmpty() || !Item.OptionsSource.empty(), Item.Id + ": a choice has options or a source");
							}
							if (Item.Kind == "stepper" || Item.Kind == "slider")
							{
								InContext.Expect(Item.Max > Item.Min && Item.Step > 0.0f, Item.Id + ": a stepper has limits and a step");
							}
						}
						viewmodel::MenuEditSession Session(*Settings);
						const auto Found = std::find_if(Settings->Items.begin(), Settings->Items.end(), [](const viewmodel::MenuItemDef& InItem) { return InItem.Id == "art_style"; });
						Session.Select(static_cast<int>(Found - Settings->Items.begin()));
						Session.AddOption("MENU_BACK");
						ConfigReader Reader;
						InContext.Expect(Reader.LoadConfigText(Session.ToText(), "menu"), "the text parses");
						const viewmodel::MenuDef Reread = viewmodel::MenuDef::FromConfig(Reader.GetConfig("menu"), Settings->Id);
						InContext.Expect(Reread.Items[static_cast<size_t>(Session.GetSelected())].Options.Size() == Found->Options.Size() + 1, "an added option is saved");
						Session.RemoveLastOption();
						InContext.Expect(!Session.IsDirty(), "removing it gives the file back"); });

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
						auto* const Widget = view::cocos::WidgetFactory::Create(ids::widgets::Keycap);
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
						const float Halfway = Bar->GetPartShownFraction("bar");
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

void AddUiStyleTests(TestSuite& InSuite)
{
	InSuite.Add("UI style: fields keep their defaults and missing keys are recorded with their path", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({"top": {"padding": 5, "anchor": "top_right"}, "slots": {"max": "many"}})", "test");
						TArray<std::string> Missing;
						const viewmodel::HudLayout Hud = viewmodel::HudLayout::FromConfig(Root.Get(), Missing);
						InContext.ExpectNear(Hud.TopPadding, 5.0f, 0.001f, "a present value is read");
						InContext.Expect(Hud.TopAnchor == model::ScreenAnchor::TopRight, "anchors are read by name");
						InContext.ExpectNear(Hud.TopFontSize, viewmodel::HudLayout().TopFontSize, 0.001f, "a missing value keeps its default");
						InContext.Expect(Hud.MaxSlots == viewmodel::HudLayout().MaxSlots, "a value of the wrong type keeps its default");
						const auto Has = [&Missing](const std::string& InPath) { return std::find(Missing.begin(), Missing.end(), InPath) != Missing.end(); };
						InContext.Expect(Has("top.font_size") && Has("slots.max") && Has("banner.hold"), "missing and wrong keys are recorded with their path");
						InContext.Expect(!Has("top.padding") && !Has("top.anchor"), "read keys are not");

						TArray<std::string> NoFile;
						const viewmodel::MenuLayout Menu = viewmodel::MenuLayout::FromConfig(nullptr, NoFile);
						InContext.Expect(!NoFile.IsEmpty(), "a missing file gives the defaults and reports every key"); });

	InSuite.Add("UI style: the shipped configs/ui files have every key", [](TestContext& InContext)
		{
						const ConfigReader& Reader = GameContext::Get<ConfigReader>();
						const auto Check = [&InContext, &Reader](const std::string& InId, const auto& InLoad)
							{
								TArray<std::string> Missing;
								InLoad(Reader.HasConfig(InId) ? &Reader.GetConfig(InId) : nullptr, Missing);
								InContext.Expect(Missing.IsEmpty(), InId + (Missing.IsEmpty() ? "" : " misses " + Missing.Front()));
							};
						Check("configs/ui/widgets.json", &viewmodel::WidgetStyle::FromConfig);
						Check("configs/ui/menu.json", &viewmodel::MenuLayout::FromConfig);
						Check("configs/ui/hud.json", &viewmodel::HudLayout::FromConfig);
						Check("configs/ui/editor.json", &viewmodel::EditorStyle::FromConfig);
						Check("configs/ui/splash.json", &viewmodel::SplashStyle::FromConfig); });
}

void AddResourceIdTests(TestSuite& InSuite)
{
	InSuite.Add("ResourceId: views a name and compares by it", [](TestContext& InContext)
		{
						constexpr model::ResourceId A{ "sfx.a" };
						InContext.Expect(A.IsValid() && !model::ResourceId().IsValid(), "an empty id is invalid");
						InContext.Expect(A == model::ResourceId("sfx.a") && A != ids::sounds::Pause, "equal by name");
						InContext.Expect(A.GetName() == "sfx.a", "the name"); });

	InSuite.Add("Handle: the last handle frees the object, copies and moves keep it", [](TestContext& InContext)
		{
						int Destroyed = 0;
						class Counted : public TRefCounted
						{
						public:
							explicit Counted(int* const InDestroyed) : Destroyed(InDestroyed) {}
						private:
							~Counted() override { ++*Destroyed; }
							int* Destroyed;
						};

						THandle<Counted> First(new Counted(&Destroyed));
						InContext.ExpectEqual(First->GetRefCount(), 1, "one handle");
						{
							THandle<Counted> Copy = First;
							InContext.ExpectEqual(First->GetRefCount(), 2, "a copy counts");
							THandle<Counted> Moved = std::move(Copy);
							InContext.Expect(!Copy && Moved && First->GetRefCount() == 2, "a move does not count twice");
						}
						InContext.Expect(Destroyed == 0 && First->GetRefCount() == 1, "still alive with one handle");
						First.Reset();
						InContext.ExpectEqual(Destroyed, 1, "freed when the last handle is released"); });

	InSuite.Add("ResourceLoadJob: loads a set step by step and holds it until taken", [](TestContext& InContext)
		{
						ResourceManager& Manager = GameContext::Get<ResourceManager>();
						ResourceSet Set;
						Set.Atlases = { "atlas.tileset_desert", "atlas.no_such_atlas" };
						Set.Sounds = { "sfx.pause" };
						ResourceLoadJob Job(Set, false);
						InContext.Expect(!Job.IsFinished() && Job.GetProgress() == 0.0f, "nothing is loaded before the first step");

						float Previous = 0.0f;
						int Steps = 0;
						while (!Job.IsFinished())
						{
							Job.Step();
							InContext.Expect(Job.GetProgress() > Previous, "progress grows with every step");
							Previous = Job.GetProgress();
							++Steps;
						}
						InContext.ExpectEqual(Steps, 3, "one step per resource");
						InContext.ExpectEqual(Job.GetProgress(), 1.0f, "progress ends at 1");
						InContext.ExpectEqual(Job.GetFailedCount(), std::size_t(1), "the unknown atlas is counted as failed");
						InContext.Expect(Manager.IsAtlasLoaded("atlas.tileset_desert"), "the atlas is loaded while the job holds it");

						{
							ResourceHolder Taken = Job.TakeResources();
							InContext.Expect(Taken.GetAtlases().Size() == 1 && Taken.GetSounds().Size() == 1, "the holder has what loaded");
							InContext.Expect(Manager.IsSoundLoaded("sfx.pause"), "the sound is loaded");
						}
						InContext.Expect(!Manager.IsAtlasLoaded("atlas.tileset_desert"), "the atlas unloads with the holder");
						InContext.Expect(!Manager.IsSoundLoaded("sfx.pause"), "the sound unloads with the holder");

						ResourceLoadJob Empty(ResourceSet(), false);
						InContext.Expect(Empty.IsFinished() && Empty.GetProgress() == 1.0f, "an empty job is finished"); });

	InSuite.Add("ResourceManifest: a level asks for its atlases and the sounds its tanks name", [](TestContext& InContext)
		{
						const ResourceManifest Manifest;
						LevelData First;
						InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), First), "level 1 loads");
						const ResourceSet WithSounds = Manifest.GetLevelResources(First, true);
						InContext.ExpectEqual(WithSounds.Atlases.Size(), size_t(2), "the tileset and one enemy");
						InContext.Expect(Contains(WithSounds.Sounds, "sfx.player_shot") && Contains(WithSounds.Sounds, "sfx.enemy_explode"), "player and enemy sounds");
						InContext.Expect(!Contains(WithSounds.Sounds, "sfx.boss_explode"), "no boss sound in level 1");
						InContext.Expect(Manifest.GetLevelResources(First, false).Sounds.IsEmpty(), "no sounds when the sound is off"); });

	InSuite.Add("WorkQueue: work runs on another thread, results come back in order on Pump()", [](TestContext& InContext)
		{
						model::WorkQueue Queue;
						const std::thread::id MainThread = std::this_thread::get_id();
						TArray<int> Results;
						bool bWorkedElsewhere = true;
						for (int Index = 0; Index < 5; ++Index)
						{
							Queue.Submit<int>(
								[Index, MainThread, &bWorkedElsewhere]()
								{
									bWorkedElsewhere = bWorkedElsewhere && std::this_thread::get_id() != MainThread;
									return Index * 10;
								},
								[&Results, MainThread, &bWorkedElsewhere](const int InValue)
								{
									bWorkedElsewhere = bWorkedElsewhere && std::this_thread::get_id() == MainThread;
									Results.PushBack(InValue);
								});
						}
						InContext.Expect(Results.IsEmpty(), "nothing is delivered before Pump");
						const auto Until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
						while (Results.Size() < 5 && std::chrono::steady_clock::now() < Until)
						{
							Queue.Pump();
							std::this_thread::sleep_for(std::chrono::milliseconds(1));
						}
						InContext.Expect(Results == TArray<int>({ 0, 10, 20, 30, 40 }), "five results, in submit order");
						InContext.Expect(bWorkedElsewhere, "work off the main thread, done on it");
						InContext.ExpectEqual(Queue.GetPendingCount(), std::size_t(0), "nothing pending at the end"); });

	InSuite.Add("WorkQueue: urgent jobs go first, Pump respects its budget", [](TestContext& InContext)
		{
						model::WorkQueue Queue;
						std::atomic<bool> bOpen{ false };
						TArray<std::string> Order;
						std::atomic<bool> bStarted{ false };
						Queue.Submit<int>([&]() { bStarted = true; while (!bOpen) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); } return 0; }, [&Order](int) { Order.PushBack("gate"); });
						while (!bStarted) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
						Queue.Submit<int>([]() { return 0; }, [&Order](int) { Order.PushBack("low"); }, model::WorkPriority::Low);
						Queue.Submit<int>([]() { return 0; }, [&Order](int) { Order.PushBack("normal"); });
						Queue.Submit<int>([]() { return 0; }, [&Order](int) { Order.PushBack("high"); }, model::WorkPriority::High);
						bOpen = true;
						Queue.WaitIdle();

						InContext.ExpectEqual(Queue.Pump(std::chrono::microseconds(0)), std::size_t(1), "a zero budget still delivers one job");
						InContext.ExpectEqual(Queue.GetPendingCount(), std::size_t(3), "the rest wait for the next frame");
						Queue.Pump();
						InContext.Expect(Order == TArray<std::string>({ "high", "gate", "normal", "low" }), "delivered high first, then normal in submit order, then low");
						InContext.ExpectEqual(Queue.GetPendingCount(), std::size_t(0), "all delivered"); });

	InSuite.Add("WorkQueue: CancelAll drops waiting, running and finished jobs without calling them", [](TestContext& InContext)
		{
						model::WorkQueue Queue;
						std::atomic<bool> bOpen{ false };
						std::atomic<bool> bStarted{ false };
						int Delivered = 0;
						Queue.Submit<int>([&]() { bStarted = true; while (!bOpen) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); } return 0; }, [&Delivered](int) { ++Delivered; });
						Queue.Submit<int>([]() { return 0; }, [&Delivered](int) { ++Delivered; });
						while (!bStarted) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
						Queue.CancelAll();
						bOpen = true;
						Queue.WaitIdle();
						Queue.Pump();
						InContext.ExpectEqual(Delivered, 0, "nothing is delivered after CancelAll");
						InContext.ExpectEqual(Queue.GetPendingCount(), std::size_t(0), "nothing is pending");

						Queue.Submit<int>([]() { return 1; }, [&Delivered](int InValue) { Delivered += InValue; });
						Queue.WaitIdle();
						Queue.CancelAll();
						Queue.Pump();
						InContext.ExpectEqual(Delivered, 0, "a finished but undelivered job is dropped too");

						Queue.Submit<int>([]() { return 5; }, [&Delivered](int InValue) { Delivered += InValue; });
						Queue.WaitIdle();
						Queue.Pump();
						InContext.ExpectEqual(Delivered, 5, "the queue works as before after a cancel"); });

	InSuite.Add("ResourceManager: a file is read on the loader thread", [](TestContext& InContext)
		{
						ResourceManager& Manager = GameContext::Get<ResourceManager>();
						TArray<unsigned char> Bytes;
						bool bDone = false;
						Manager.ReadFileAsync(PathOf(ids::configs::PlayerTank, model::ResourceKind::Config), [&Bytes, &bDone](TArray<unsigned char> InBytes) { Bytes = std::move(InBytes); bDone = true; });
						const auto Until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
						while (!bDone && std::chrono::steady_clock::now() < Until)
						{
							Manager.GetQueue().Pump();
							std::this_thread::sleep_for(std::chrono::milliseconds(1));
						}
						InContext.Expect(bDone && Bytes.Size() > 10 && Bytes[0] == '{', "the bytes of the config arrive"); });

	InSuite.Add("Atlases: an async load decodes on the worker, shares one load and unloads with the last handle", [](TestContext& InContext)
		{
						ResourceManager& Manager = GameContext::Get<ResourceManager>();
						const std::string Atlas = "atlas.tileset_desert";
						const std::string Frame = ResourceManifest::GetTilesetFrame("desert", "ground_1");
						InContext.Expect(!Manager.IsAtlasLoaded(Atlas), "not loaded before");

						AtlasHandle First;
						AtlasHandle Second;
						int Calls = 0;
						Manager.AcquireAtlasAsync(Atlas, [&](AtlasHandle InHandle) { First = std::move(InHandle); ++Calls; });
						Manager.AcquireAtlasAsync(Atlas, [&](AtlasHandle InHandle) { Second = std::move(InHandle); ++Calls; });
						InContext.Expect(!Manager.IsAtlasLoaded(Atlas), "still loading right after the request");
						const auto Until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
						while (Calls < 2 && std::chrono::steady_clock::now() < Until)
						{
							Manager.GetQueue().Pump();
							std::this_thread::sleep_for(std::chrono::milliseconds(1));
						}
						InContext.ExpectEqual(Calls, 2, "both requests are answered");
						InContext.Expect(First && First.Get() == Second.Get(), "one atlas object for both");
						InContext.Expect(Manager.IsAtlasLoaded(Atlas) && HasFrame(Frame), "loaded with its frames");
						First.Reset();
						InContext.Expect(Manager.IsAtlasLoaded(Atlas), "kept by the other handle");
						Second.Reset();
						InContext.Expect(!Manager.IsAtlasLoaded(Atlas) && !HasFrame(Frame), "unloaded with the last handle");

						bool bFailed = false;
						bool bAnswered = false;
						Manager.AcquireAtlasAsync("atlas.no_such_atlas", [&](AtlasHandle InHandle) { bFailed = !InHandle; bAnswered = true; });
						InContext.Expect(bAnswered && bFailed, "an unknown atlas is answered at once with an empty handle"); });

	InSuite.Add("Atlases: ids resolve to shipped files and none is unused", [](TestContext& InContext)
		{
						ResourceManager& Manager = GameContext::Get<ResourceManager>();
						cocos2d::FileUtils* const Files = cocos2d::FileUtils::getInstance();
						const TArray<FPersistentString> Paths{ Manager.GetTable().GetPaths(model::ResourceKind::Atlas) };
						InContext.Expect(!Paths.IsEmpty(), "atlas ids are listed");
						for (const FPersistentString Path : Paths)
						{
							const std::string PathText{ Path.View() };
							InContext.Expect(Files->isFileExist(PathText), "atlas file exists: " + PathText);
						}
						const std::filesystem::path Root = std::filesystem::path(Files->fullPathForFilename("textures/common.plist")).parent_path();
						for (const auto& File : std::filesystem::recursive_directory_iterator(Root))
						{
							if (File.path().extension() == ".plist")
							{
								const std::string Relative = "textures/" + std::filesystem::relative(File.path(), Root).generic_string();
								InContext.Expect(std::find(Paths.begin(), Paths.end(), Relative) != Paths.end(), "atlas file is in the table: " + Relative);
							}
						}
						InContext.Expect(!Manager.AcquireAtlas("atlas.no_such_atlas"), "an unknown atlas gives an empty handle"); });

	InSuite.Add("ResourceTable: ids map to paths, overrides replace them", [](TestContext& InContext)
		{
						const auto Base = JsonConfigNode::Parse(R"({"sounds":{"sfx.a":"sounds/a.wav"},"atlases":{"atlas.x":"textures/x.plist"}})", "test");
						model::ResourceTable Table;
						InContext.Expect(Table.FromConfig(*Base), "a valid table is read");
						const model::ResourceEntry* const Found = Table.Find(model::ResourceId("sfx.a"));
						InContext.Expect(Found && Found->Path.View() == "sounds/a.wav" && Found->Kind == model::ResourceKind::Sound, "a sound id");
						InContext.Expect(Table.Find("sfx.missing") == nullptr, "an unknown id is not found");
						InContext.Expect(Table.GetIds(model::ResourceKind::Atlas).Size() == 1, "ids by kind");

						const auto Override = JsonConfigNode::Parse(R"({"sounds":{"sfx.a":"mod/a.ogg","sfx.b":"mod/b.ogg"},"atlases":{"sfx.a":"bad"}})", "test");
						InContext.ExpectEqual(Table.ApplyOverrides(*Override), std::size_t(2), "two entries change, the one of another kind is refused");
						InContext.Expect(Table.Find("sfx.a")->Path == "mod/a.ogg" && Table.Find("sfx.b") != nullptr, "override and new id");

						const auto Duplicate = JsonConfigNode::Parse(R"({"sounds":{"x":"a"},"fonts":{"x":"b"}})", "test");
						model::ResourceTable Bad;
						InContext.Expect(!Bad.FromConfig(*Duplicate), "an id in two sections is reported"); });

	InSuite.Add("ResourceTable: a section can be the path of another config", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({"sounds":"sounds.json","fonts":"missing.json","configs":{"cfg.a":"a.json"}})", "test");
						const auto SoundsFile = JsonConfigNode::Parse(R"({"sounds":{"sfx.a":"a.wav"}})", "test");
						const model::ResourceTable::ConfigResolver Resolver = [&SoundsFile](const std::string& InPath) -> const model::IConfigNode*
							{
								return InPath == "sounds.json" ? SoundsFile.Get() : nullptr;
							};
						model::ResourceTable Table;
						InContext.Expect(!Table.FromConfig(*Root, Resolver), "a missing section file is reported");
						InContext.Expect(Table.Find("sfx.a") && Table.Find("sfx.a")->Path == "a.wav", "the section from another file");
						InContext.Expect(Table.Find("cfg.a") != nullptr, "an inline section next to it still reads"); });

	InSuite.Add("ConfigReader: parsed values use the engine-free JSON variant", [](TestContext& InContext)
		{
						ConfigReader Reader;
						const std::string Text = R"({"count":3,"enabled":true,"items":["text",null,2.5],"nested":{"name":"config"}})";
						InContext.Expect(Reader.LoadConfigText(Text, "variant"), "an object config loads");
						const model::JsonValue& Values = Reader.GetObjectData("variant").Values;
						const model::JsonValue::Array& Items = Values.Get("items").GetArray();
						InContext.Expect(Values.Get("count").AsInt() == 3 && Values.Get("enabled").AsBool(), "number and boolean values keep their types");
						InContext.Expect(Items.Size() == 3 && Items[0].AsString() == "text" && Items[1].IsNull() && Items[2].AsDouble() == 2.5, "arrays preserve strings, null and decimals");
						InContext.Expect(Values.Get("nested").GetString("name", "") == "config", "nested objects remain readable");
						InContext.Expect(!Reader.LoadConfigText("[]", "not_object"), "a non-object root is rejected"); });

	InSuite.Add("Object configs: look and balance parts are merged into the object values", [](TestContext& InContext)
		{
						const model::JsonValue::Object Brick = GameContext::Get<ObjectsFactory>().ReadValues(config_refs::ResolveId(ids::configs::WallBrick).View());
						InContext.Expect(DataConverter::GetString(Brick, "hit_effect", "") == "hit_brick", "hit_effect comes from the look part");
						InContext.Expect(DataConverter::GetInt(Brick, "cell_health", 0) == 2, "cell_health comes from the balance part");
						InContext.Expect(DataConverter::GetString(Brick, "texture_path", "") == "wall_brick", "the schema keys stay");
						const model::JsonValue::Object Wreck = GameContext::Get<ObjectsFactory>().ReadValues(config_refs::ResolveId(ids::configs::TankWreck).View());
						InContext.Expect(DataConverter::GetFloat(Wreck, "lifetime_seconds", 0.0f) > 0.0f, "the tank wreck lifetime is balance"); });

	InSuite.Add("Config ids: every registered config exists, every config file is registered, every id inside JSON resolves", [](TestContext& InContext)
		{
						ResourceManager& Manager = GameContext::Get<ResourceManager>();
						const ConfigReader& Reader = GameContext::Get<ConfigReader>();
						const TArray<FPersistentString> RegisteredPaths{ Manager.GetTable().GetPaths(model::ResourceKind::Config) };
						for (const FPersistentString Path : RegisteredPaths)
						{
							const std::string PathText{ Path.View() };
							InContext.Expect(Reader.HasConfig(PathText), "registered config is loaded: " + PathText);
						}
						for (const FPersistentString ConfigId : Reader.GetConfigIds("configs/"))
						{
							const std::string Path{ ConfigId.View() };
							const bool bRegistry = Path.compare(0, 18, "configs/resources/") == 0 || Path == ResourcesConfig.View();
							InContext.Expect(bRegistry || std::find(RegisteredPaths.begin(), RegisteredPaths.end(), Path) != RegisteredPaths.end(), "config file is registered: " + Path);
							InContext.Expect(Path.find('/', 8) != std::string::npos || Path == ResourcesConfig.View(), "config file sits in a folder: " + Path);
						}

						const TFunction<void(const model::IConfigNode&, const std::string&), UiCallbackInlineSize> CheckValue = [&](const model::IConfigNode& InValue, const std::string& InWhere)
							{
								std::string Text;
								if (InValue.ReadSelf(Text))
								{
									if (Text.compare(0, 4, "cfg.") == 0)
									{
										InContext.Expect(Manager.GetTable().Find(Text) != nullptr, "id in " + InWhere + " resolves: " + Text);
									}
								}
								for (const std::string& Key : InValue.GetKeys())
								{
									CheckValue(*InValue.FindChild(Key), InWhere);
								}
								for (std::size_t Index = 0; Index < InValue.GetItemCount(); ++Index)
								{
									CheckValue(*InValue.GetItem(Index), InWhere);
								}
							};
						for (const FPersistentString RegisteredPath : RegisteredPaths)
						{
							const std::string Path{ RegisteredPath.View() };
							CheckValue(Reader.GetConfig(Path), Path);
						} });

	InSuite.Add("Config groups: enemies skip non-enemy files, levels come sorted", [](TestContext& InContext)
		{
						const TArray<std::string> Enemies = config_refs::ListGroup(ids::config_groups::Enemies);
						InContext.Expect(std::find(Enemies.begin(), Enemies.end(), "configs/objects/movables/tanks/enemies/Sniper.json") != Enemies.end(), "Sniper is listed");
						for (const std::string& Path : Enemies)
						{
							InContext.Expect(Path.find("spawned") == std::string::npos, "not a spawnable enemy: " + Path);
						}
						const TArray<std::string> Levels = config_refs::ListGroup(ids::config_groups::Levels);
						InContext.Expect(Levels.Size() >= 7 && Levels.Front().find("level_1.") != std::string::npos && Levels[5].find("level_6.") != std::string::npos, "levels in order");
						InContext.Expect(config_refs::ResolveName("").IsEmpty(), "an empty name gives no path"); });

	InSuite.Add("ResourceManager: every id in code resolves, every file exists and none is unused", [](TestContext& InContext)
		{
						ResourceManager& Manager = GameContext::Get<ResourceManager>();
						cocos2d::FileUtils* const Files = cocos2d::FileUtils::getInstance();
						const auto CheckGroup = [&](const auto& InIds, const model::ResourceKind InKind)
							{
								for (const model::ResourceId& Id : InIds)
								{
									const std::string Path{ Manager.ResolvePath(Id, InKind).View() };
									InContext.Expect(!Path.empty() && Files->isFileExist(Path), "id resolves to an existing file: " + std::string(Id.GetName()));
								}
							};
						CheckGroup(ids::sounds::All, model::ResourceKind::Sound);
						CheckGroup(ids::fonts::All, model::ResourceKind::Font);
						CheckGroup(ids::configs::All, model::ResourceKind::Config);
						CheckGroup(ids::images::All, model::ResourceKind::Image);

						const auto CheckFolder = [&](const model::ResourceKind InKind, const std::string& InExtension)
							{
								const TArray<FPersistentString> Paths{ Manager.GetTable().GetPaths(InKind) };
								const std::string First{ Paths.Front().View() };
								const std::string Sample = Files->fullPathForFilename(First);
								const std::string Folder = First.substr(0, First.find('/') + 1);
								for (const auto& File : std::filesystem::directory_iterator(std::filesystem::path(Sample).parent_path()))
								{
									if (File.path().extension() == InExtension)
									{
										const std::string Relative = Folder + File.path().filename().string();
										InContext.Expect(std::find(Paths.begin(), Paths.end(), Relative) != Paths.end(), "file is in the table: " + Relative);
									}
								}
							};
						CheckFolder(model::ResourceKind::Sound, ".wav");
						CheckFolder(model::ResourceKind::Font, ".ttf"); });

	InSuite.Add("Sounds: a config names any sound of the resource table", [](TestContext& InContext)
		{
						ResourceManager& Manager = GameContext::Get<ResourceManager>();
						const auto Mod = JsonConfigNode::Parse(R"({"sounds":{"sfx.test_laser":"sounds/pause.wav"}})", "test");
						Manager.ApplyOverrides(*Mod);

						const auto Config = JsonConfigNode::Parse(R"({"sound_explode":"sfx.test_laser","sound_hit":"sfx.no_such_sound",
				"weapons":[{"id":"laser","sound":"sfx.test_laser"},{"id":"quiet"}],
				"abilities":[{"type":"Buff","buff":"shield","sound":"sfx.player_shot"}]})", "test");
						const TankDef Def = TankLoader::ReadTank(*Config);
						InContext.Expect(Def.ExplodeSound.IsValid() && Def.ExplodeSound.GetName() == "sfx.test_laser", "a new sound id is usable from a config");
						InContext.Expect(!Def.HitSound.IsValid() && !Def.ArmorSound.IsValid(), "an unknown or missing sound id means silence");
						InContext.Expect(Def.Weapons.Size() == 2 && Def.Weapons[0].FireSound.IsValid() && !Def.Weapons[1].FireSound.IsValid(), "weapon sounds");
						InContext.Expect(Def.Abilities.Size() == 1 && Def.Abilities[0].ActivateSound == ids::sounds::PlayerShot, "ability sound");
						InContext.Expect(PathOf(Def.ExplodeSound, model::ResourceKind::Sound) == "sounds/pause.wav", "the id resolves to its file"); });

	InSuite.Add("Sounds: shipped tanks name valid sounds", [](TestContext& InContext)
		{
						const ConfigReader& Reader = GameContext::Get<ConfigReader>();
						const TankDef Player = TankLoader::ReadTank(Reader.GetConfig(PlayerTankPath()));
						InContext.Expect(Player.ExplodeSound.IsValid() && Player.HitSound.IsValid() && Player.ArmorSound.IsValid(), "the player hit and explode sounds");
						InContext.Expect(!Player.Weapons.IsEmpty() && Player.Weapons[0].FireSound.IsValid(), "the player cannon shot");
						for (const std::string& Id : config_refs::ListGroup(ids::config_groups::Enemies))
						{
							InContext.Expect(TankLoader::ReadTank(Reader.GetConfig(Id)).ExplodeSound.IsValid(), "explode sound: " + Id);
						} });

	InSuite.Add("ResourceManager: a missing id gives an empty path", [](TestContext& InContext)
		{
						ResourceManager Manager;
						InContext.Expect(Manager.ResolvePath(model::ResourceId("sfx.no_such_sound"), model::ResourceKind::Sound).IsEmpty(), "unknown id");
						InContext.Expect(Manager.ResolvePath(ids::sounds::PlayerShot, model::ResourceKind::Font).IsEmpty(), "wrong kind");
						InContext.Expect(Manager.GetStatus().IsMissing("fonts", "sfx.player_shot"), "recorded missing"); });

	InSuite.Add("ResourceStatusBook: unchecked, ok and missing; a missing one is reported once and forgotten on demand", [](TestContext& InContext)
		{
						model::ResourceStatusBook Book;
						InContext.Expect(Book.Get("atlas", "a") == model::ResourceState::Unchecked, "unchecked at first");
						Book.MarkOk("atlas", "a");
						InContext.Expect(Book.Get("atlas", "a") == model::ResourceState::Ok && Book.Get("frame", "a") == model::ResourceState::Unchecked, "ok, per kind");
						InContext.Expect(Book.MarkMissing("frame", "b"), "first failure is reported");
						InContext.Expect(!Book.MarkMissing("frame", "b"), "the second is not");
						InContext.Expect(Book.Count(model::ResourceState::Missing) == 1 && Book.GetMissing() == TArray<std::string>{ "frame b" }, "listed");
						Book.ForgetMissing();
						InContext.Expect(Book.Get("frame", "b") == model::ResourceState::Unchecked && Book.Get("atlas", "a") == model::ResourceState::Ok, "missing forgotten, ok kept");
						InContext.Expect(Book.MarkMissing("frame", "b"), "reported again after forgetting"); });

	InSuite.Add("ResourceManager: asked before the configs are read, it does not stick with an empty table (startup order)", [](TestContext& InContext)
		{
						ResourceManager Manager;
						const ConfigReader Empty;
						Manager.SetConfigReader(&Empty);
						InContext.Expect(Manager.ResolvePath(ids::fonts::Plain, model::ResourceKind::Font).IsEmpty(), "no path before the configs");
						InContext.Expect(!Manager.IsTableLoaded(), "the table is not marked loaded");
						InContext.ExpectEqual(Manager.GetStatus().Count(model::ResourceState::Missing), std::size_t(0), "nothing marked missing for good");
						Manager.SetConfigReader(nullptr);
						InContext.Expect(!Manager.ResolvePath(ids::fonts::Plain, model::ResourceKind::Font).IsEmpty(), "the font resolves once the configs are read");
						InContext.Expect(Manager.IsTableLoaded(), "then the table is loaded"); });

	InSuite.Add("ResourceManager: a missing frame gives the placeholder, recorded once; a missing atlas is not tried again", [](TestContext& InContext)
		{
						ResourceManager Manager;
						cocos2d::SpriteFrame* const Missing = Manager.FindFrame("no_such_frame");
						InContext.Expect(Missing && Manager.IsPlaceholder(Missing), "placeholder instead of nullptr");
						InContext.Expect(Manager.FindFrame("no_such_frame") == Missing, "the same placeholder");
						InContext.Expect(Manager.GetStatus().IsMissing(ResourceManager::FrameKind, "no_such_frame"), "recorded missing");
						InContext.Expect(!Manager.IsPlaceholder(Manager.FindFrame("bonus_ammo")), "a real frame is returned as is");
						InContext.Expect(Manager.GetStatus().Get(ResourceManager::FrameKind, "bonus_ammo") == model::ResourceState::Ok, "recorded ok");
						InContext.Expect(!static_cast<bool>(Manager.AcquireAtlas("atlas.no_such_atlas")), "unknown atlas");
						InContext.Expect(Manager.GetStatus().IsMissing("atlases", "atlas.no_such_atlas"), "recorded missing");
						InContext.Expect(static_cast<bool>(Manager.AcquireAtlas("atlas.enemy_boss")), "a known atlas loads");
						InContext.Expect(Manager.GetStatus().Get("atlases", "atlas.enemy_boss") == model::ResourceState::Ok, "recorded ok"); });

	InSuite.Add("ResourceManifest: global atlases and tilesets come from the referenced file", [](TestContext& InContext)
		{
						const ResourceManifest Manifest;
						InContext.Expect(Manifest.GetGlobalAtlases().Size() == 3, "three global atlases");
						InContext.Expect(!Manifest.GetTilesetAtlas("desert").empty(), "tilesets are read"); });
}


void AddGameContextTests(TestSuite& InSuite)
{
	using TestManagers = TTypeList<LoggedManager<1>, LoggedManager<2>, LoggedManager<3>>;
	static_assert(TypeIndexOf<LoggedManager<3>, TestManagers>::value == 2, "TypeIndexOf");
	static_assert(IsInTypeList<LoggedManager<2>, TestManagers>::value && !IsInTypeList<int, TestManagers>::value, "IsInTypeList");

	InSuite.Add("TManagerSet: creates in list order, destroys in reverse, once", [](TestContext& InContext)
		{
						GLifetimeLog.Clear();
						{
							TManagerSet<TestManagers> Managers;
							InContext.Expect(GLifetimeLog.IsEmpty() && !Managers.IsCreated(), "nothing before Create()");
							Managers.Create();
							Managers.Create();
							InContext.Expect(GLifetimeLog == TArray<int>{ 1, 2, 3 }, "created once, in list order");
							InContext.Expect(&Managers.Get<LoggedManager<2>>() == &Managers.Get<LoggedManager<2>>(), "the same instance");
							Managers.Destroy();
							InContext.Expect(GLifetimeLog == TArray<int>{ 1, 2, 3, -3, -2, -1 }, "destroyed in reverse order");
							Managers.Create();
						}
						InContext.Expect(GLifetimeLog.Size() == 12 && GLifetimeLog.Back() == -1, "the destructor destroys what is left"); });

	InSuite.Add("GameContext: the game runs with every manager created", [](TestContext& InContext)
		{
						const GameContext& Context = GameContext::Get();
						InContext.Expect(Context.IsInitialized(), "initialized");
						InContext.Expect(&Context.GetManager<ConfigReader>() == &GameContext::Get<ConfigReader>(), "one ConfigReader"); });
}


} // namespace game::tests
