#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/WidgetLayoutHeadlessTests.h"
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
#include "model/ui/PressBehavior.h"
#include "model/ui/OutlinePath.h"
#include "model/ui/SliderMath.h"
#include "model/input/NavRepeat.h"
#include "model/ui/NavScore.h"
#include "model/ui/ListScroll.h"
#include "model/ui/GradientMesh.h"
#include "model/input/ActionTrigger.h"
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
void AddWidgetLayoutHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("Press: a release over the button is a click, off it or after a cancel is not", [](TestContext& InContext)
		{
			model::PressBehavior Press;
			InContext.Expect(!Press.Release(true), "a release without a press is nothing");
			Press.Press(-1);
			InContext.ExpectEqual(Press.GetZone(), -1, "the zone it started on");
			InContext.Expect(Press.Release(true), "released over the button");
			InContext.Expect(!Press.IsHeld() && Press.GetZone() == 0, "the press ended");
			Press.Press(0);
			InContext.Expect(!Press.Release(false), "released off the button");
			Press.Press(0);
			Press.Cancel();
			InContext.Expect(!Press.Release(true), "cancelled"); });
	InSuite.Add("Press: a hold repeats after the delay, only over its zone, and is then no click", [](TestContext& InContext)
		{
			const model::RepeatRules Rules{ 0.5f, 0.25f };
			InContext.ExpectEqual(model::CountRepeats(0.0f, 0.25f, Rules), 0, "before the delay");
			InContext.ExpectEqual(model::CountRepeats(0.25f, 0.5f, Rules), 1, "at the delay");
			InContext.ExpectEqual(model::CountRepeats(0.5f, 1.0f, Rules), 2, "two rates later");
			InContext.ExpectEqual(model::CountRepeats(0.5f, 1.0f, model::RepeatRules{ 0.5f, 0.0f }), 0, "no rate: once");
			model::PressBehavior Press;
			Press.Press(1);
			InContext.Expect(!Press.Repeat(0.25f, true, Rules), "too early");
			InContext.Expect(Press.Repeat(0.25f, true, Rules), "first repeat");
			InContext.Expect(!Press.Repeat(0.25f, false, Rules), "off the zone");
			InContext.Expect(Press.Repeat(1.0f, true, Rules), "a long frame acts once");
			InContext.Expect(!Press.Release(true), "a repeated hold is no click");
			Press.Press(1);
			Press.Repeat(0.25f, true, Rules);
			InContext.Expect(Press.Release(true), "a short hold is still a click");
			Press.Press(1);
			InContext.Expect(!Press.Repeat(1.0f, false, Rules), "held off the zone");
			InContext.Expect(Press.Release(true), "a hold that never acted is still a click"); });
	InSuite.Add("Press: the repeat timing comes from the widget style file", [](TestContext& InContext)
		{
			ConfigReader Reader;
			InContext.Expect(Reader.LoadConfigText(R"({ "repeat": { "delay": 0.6, "rate": 0.2 } })", "style"), "the text parses");
			TArray<std::string> Missing;
			const viewmodel::WidgetStyle Style{ viewmodel::WidgetStyle::FromConfig(&Reader.GetConfig("style"), Missing) };
			InContext.ExpectNear(Style.Repeat.Delay, 0.6f, 0.001f, "delay");
			InContext.ExpectNear(Style.Repeat.Rate, 0.2f, 0.001f, "rate"); });
	InSuite.Add("WidgetLayout: a row centres its children as one group with a fixed gap", [](TestContext& InContext)
		{
						model::LayoutRules Rules;
						Rules.Kind = model::LayoutKind::Row;
						Rules.Gap = 10.0f;
						Rules.Padding = model::Vec2f(5.0f, 2.0f);
						TArray<model::LayoutChild> Items(2);
						Items[0].Size = model::Vec2f(20.0f, 10.0f);
						Items[1].Size = model::Vec2f(30.0f, 16.0f);
						const model::Vec2f Size{ model::widget_layout::Arrange(Rules, Items) };
						InContext.Expect(Size.IsNear(model::Vec2f(70.0f, 20.0f), 0.001f), "the size is the content plus padding");
						InContext.ExpectNear(Items[0].Position.X, -20.0f, 0.001f, "first child, group centred");
						InContext.ExpectNear(Items[1].Position.X, 15.0f, 0.001f, "second child after the gap");
						InContext.ExpectNear(Items[0].Position.Y, 0.0f, 0.001f, "centred across");

						Rules.FixedSize = model::Vec2f(200.0f, 0.0f);
						Rules.MainAlign = model::LayoutAlign::Start;
						Rules.CrossAlign = model::LayoutAlign::Start;
						const model::Vec2f Wide{ model::widget_layout::Arrange(Rules, Items) };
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
						const model::Vec2f Size{ model::widget_layout::Arrange(Column, Items) };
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
						const model::Vec2f StackSize{ model::widget_layout::Arrange(Stack, Layers) };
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
						const model::Vec2f GridSize{ model::widget_layout::Arrange(Grid, Cells) };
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
						const model::Vec2f GridSize{ model::widget_layout::Arrange(Grid, Cells) };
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


	InSuite.Add("WidgetDef: a widget file is read into rules, children and colors", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(R"({"layout":"row","gap":6,"padding":[4,2],"size":[0,24],"main_align":"start","on_click":"cmd.go",
				"children":[{"type":"icon","id":"image","frame":"x","size":[18,18]},
				{"type":"rect","fill_parent":true,"fill":[1,2,3,200],"border":"accent","border_width":2},{"type":"label","id":"text","text_color":"good","shrink":true},{"type":"bogus"}]})", "test") };
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Def{ viewmodel::WidgetDef::FromConfig(*Root, "demo", Missing) };
						InContext.Expect(Def.Rules.Kind == model::LayoutKind::Row && Def.Rules.MainAlign == model::LayoutAlign::Start, "layout and alignment by name");
						InContext.Expect(Def.Rules.Padding.IsNear(model::Vec2f(4.0f, 2.0f), 0.001f) && Def.Rules.FixedSize.IsNear(model::Vec2f(0.0f, 24.0f), 0.001f), "padding and size");
						InContext.Expect(Def.OnClick == "cmd.go" && Def.Children.Size() == 4, "command and children");
						InContext.Expect(Def.Children[1].FillColor.bLiteral && Def.Children[1].FillColor.Literal == model::Color(1, 2, 3, 200), "a color as numbers");
						InContext.Expect(Def.Children[1].BorderColor.Name == "accent" && Def.Children[1].bFill, "a color by name; fill_parent");
						InContext.Expect(Def.Children[2].bShrinkToFit && Def.Children[2].TextColor.Name == "good", "shrink and text color");
						InContext.Expect(Missing.Size() == 1 && Missing[0] == "demo.children[3].type", "an unknown part type is recorded with its path");
						const viewmodel::WidgetColors Colors;
						InContext.Expect(Colors.Find("button_border") && !Colors.Find("nope"), "shared colors are found by name"); });


	InSuite.Add("UiWidget: every widget file survives a save: ToConfig, text, parse and read again gives the same widget", [](TestContext& InContext)
		{
						const ConfigReader& Reader{ GameContext::Get<ConfigReader>() };
						size_t Checked{ 0 };
						for (const FPersistentString WidgetId : Reader.GetConfigIds("configs/ui/widgets/"))
						{
							const std::string Path{ WidgetId.View() };
							TArray<std::string> Missing;
							const viewmodel::WidgetDef First{ viewmodel::WidgetDef::FromConfig(Reader.GetConfig(Path), Path, Missing) };
							const model::JsonValue Saved{ First.ToConfig() };
							bool bParsed{ false };
							const auto Again{ JsonConfigNode::Parse(Saved.ToString(), Path, &bParsed) };
							InContext.Expect(bParsed, Path + ": the saved text parses");
							if (!bParsed)
							{
								continue;
							}
							const viewmodel::WidgetDef Second{ viewmodel::WidgetDef::FromConfig(*Again, Path, Missing) };
							InContext.Expect(Second.ToConfig() == Saved, Path + ": nothing is lost or changed by a save");
							InContext.Expect(Second.Children.Size() == First.Children.Size(), Path + ": same children");
							++Checked;
						}
						InContext.Expect(Checked > 20, "the widget files were found"); });

	InSuite.Add("UiWidget: a variant overrides layout keys and named children; the base and the variants block are kept", [](TestContext& InContext)
		{
						const std::string Text{ R"({"layout": "row", "gap": 10, "children": [{"id": "icon", "type": "icon", "size": [40, 40]}, {"id": "name", "type": "label", "font_size": 20}], "variants": {"compact": {"gap": 2, "children": {"icon": {"size": [20, 20]}, "name": {"visible": false}}}}})" };
						const auto Node{ JsonConfigNode::Parse(Text, "variant test") };
						TArray<std::string> Missing;
						const viewmodel::WidgetDef Base{ viewmodel::WidgetDef::FromConfig(*Node, "t", Missing) };
						const viewmodel::WidgetDef Compact{ viewmodel::WidgetDef::FromConfig(*Node, "t", Missing, "compact") };
						const viewmodel::WidgetDef Unknown{ viewmodel::WidgetDef::FromConfig(*Node, "t", Missing, "huge") };
						InContext.ExpectNear(Base.Rules.Gap, 10.0f, 0.001f, "no variant: the base gap");
						InContext.ExpectNear(Compact.Rules.Gap, 2.0f, 0.001f, "the variant gap");
						InContext.ExpectNear(Compact.Children[0].Size.X, 20.0f, 0.001f, "the variant overrides a child by id");
						InContext.Expect(Base.Children[1].bVisible && !Compact.Children[1].bVisible, "and a child's visibility");
						InContext.ExpectNear(Unknown.Rules.Gap, 10.0f, 0.001f, "an unknown variant changes nothing");
						InContext.Expect(Compact.ToConfig().Get("variants").Has("compact"), "a save keeps the variants block"); });


	InSuite.Add("RichText: {icon:name} markers split a text into text and icon runs, broken markers stay text", [](TestContext& InContext)
		{
						const auto Runs{ model::SplitIconMarkup("Cost {icon:coin} 5") };
						InContext.Expect(Runs.Size() == 3 && !Runs[0].bIcon && Runs[0].Value == "Cost " && Runs[1].bIcon && Runs[1].Value == "coin" && Runs[2].Value == " 5", "text, icon, text");
						InContext.Expect(model::SplitIconMarkup("{icon:a}{icon:b}").Size() == 2, "two icons in a row");
						const auto Broken{ model::SplitIconMarkup("a {icon:} b {icon:c") };
						InContext.Expect(Broken.Size() == 1 && !Broken[0].bIcon && Broken[0].Value == "a {icon:} b {icon:c", "empty and unfinished markers stay text");
						InContext.Expect(model::SplitIconMarkup("").IsEmpty(), "empty text has no runs"); });


	InSuite.Add("HoverBook: the highest layer under the pointer wins, a modal layer hides the rest, inactive entries are skipped", [](TestContext& InContext)
		{
						model::HoverBook Book;
						const int Low{ Book.Add(model::RectF(0.0f, 0.0f, 100.0f, 100.0f), 0) };
						const int High{ Book.Add(model::RectF(20.0f, 20.0f, 30.0f, 30.0f), 5) };
						const int Tied{ Book.Add(model::RectF(20.0f, 20.0f, 30.0f, 30.0f), 5) };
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


	InSuite.Add("WidgetEditSession: numbers step within their range, undo and redo restore them, only fitting numbers apply, dirty follows the saved text", [](TestContext& InContext)
		{
						const auto Node{ JsonConfigNode::Parse(R"({"layout": "row", "gap": 4, "children": [{"id": "name", "type": "label", "font_size": 20}, {"id": "box", "type": "rect", "size": [10, 10], "opacity": 1}]})", "edit test") };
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
						const auto Entries{ config_refs::ListGroupEntries(ids::config_groups::Views) };
						InContext.Expect(!Entries.IsEmpty(), "views are registered");
						UiStyle& Style{ GameContext::Get<UiStyle>() };
						for (const config_refs::GroupEntry& Entry : Entries)
						{
							const viewmodel::ViewDef View{ viewmodel::ViewDef::FromConfig(config_refs::GetConfig(model::ResourceId(Entry.Id)), Entry.Id) };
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
						const size_t Count{ Source->Items.Size() };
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
						const std::string Text{ Session.ToText() };
						ConfigReader Reader;
						InContext.Expect(Reader.LoadConfigText(Text, "menu"), "the text parses");
						const viewmodel::MenuDef Reread{ viewmodel::MenuDef::FromConfig(Reader.GetConfig("menu"), Source->Id) };
						InContext.Expect(Reread.Items.Size() == Session.GetDef().Items.Size() && Reread.Items[0].bDebug, "the saved text reads back as the same menu"); });

	InSuite.Add("Trigger: a hold fires once after its time, an early release asks to hold and drains", [](TestContext& InContext)
		{
			const model::TriggerRules Rules;
			model::TriggerTracker Hold;
			Hold.SetTrigger(model::ActionTrigger::Hold);
			InContext.Expect(!Hold.Press(Rules) && !Hold.Advance(0.4f, Rules), "not yet");
			InContext.ExpectNear(Hold.GetProgress(), 0.5f, 0.001f, "half way");
			InContext.Expect(!Hold.Release() && Hold.IsAskingToHold(), "let go early");
			Hold.Advance(2.0f, Rules);
			InContext.Expect(Hold.IsIdle(), "drained");
			Hold.Press(Rules);
			InContext.Expect(Hold.Advance(0.9f, Rules) && !Hold.Advance(0.9f, Rules), "fires once");
			Hold.Release();
			InContext.Expect(!Hold.IsAskingToHold(), "a finished hold asks nothing"); });
	InSuite.Add("Trigger: press, release, down and double click each fire at their own moment", [](TestContext& InContext)
		{
			const model::TriggerRules Rules;
			model::TriggerTracker Tracker;
			InContext.Expect(Tracker.Press(Rules) && !Tracker.Release(), "press");
			Tracker.SetTrigger(model::ActionTrigger::Release);
			InContext.Expect(!Tracker.Press(Rules) && Tracker.Release(), "release");
			Tracker.SetTrigger(model::ActionTrigger::Down);
			InContext.Expect(Tracker.Press(Rules) && Tracker.Advance(0.4f, Rules), "down acts and repeats");
			Tracker.Release();
			Tracker.SetTrigger(model::ActionTrigger::DoubleClick);
			InContext.Expect(!Tracker.Press(Rules), "first click");
			Tracker.Release();
			Tracker.Advance(0.1f, Rules);
			InContext.Expect(Tracker.Press(Rules), "second click in time");
			Tracker.Release();
			Tracker.Press(Rules);
			Tracker.Release();
			Tracker.Advance(1.0f, Rules);
			InContext.Expect(!Tracker.Press(Rules), "too late is a first click again"); });
	InSuite.Add("Nav score: a grid moves to the neighbour on screen, a column stays a column", [](TestContext& InContext)
		{
			using model::NavDirection;
			const model::RectF Current(0.0f, 100.0f, 100.0f, 40.0f);
			// Right neighbour, the one below, the one below right, and a side button far right and much lower.
			const TArray<model::RectF> Items{ model::RectF(110.0f, 100.0f, 100.0f, 40.0f), model::RectF(0.0f, 50.0f, 100.0f, 40.0f),
				model::RectF(110.0f, 50.0f, 100.0f, 40.0f) };
			InContext.ExpectEqual(model::FindNeighbour(Current, Items, NavDirection::Right), 0, "right");
			InContext.ExpectEqual(model::FindNeighbour(Current, Items, NavDirection::Down), 1, "down stays in the column");
			InContext.ExpectEqual(model::FindNeighbour(Current, Items, NavDirection::Up), -1, "nothing above");
			InContext.ExpectEqual(model::FindNeighbour(Current, Items, NavDirection::Left), -1, "nothing left");
			const TArray<model::RectF> Far{ model::RectF(600.0f, -300.0f, 100.0f, 40.0f) };
			InContext.ExpectEqual(model::FindNeighbour(Current, Far, NavDirection::Right), 0, "a diagonal side button is still reached");
			InContext.ExpectEqual(model::FindNeighbour(Current, Far, NavDirection::Down), -1, "but not by down: another column");
			const TArray<model::RectF> Stacked{ model::RectF(30.0f, 40.0f, 80.0f, 40.0f), model::RectF(-20.0f, 160.0f, 100.0f, 40.0f) };
			InContext.ExpectEqual(model::FindNeighbour(Current, Stacked, NavDirection::Right), -1, "straight below is not to the right");
			InContext.ExpectEqual(model::FindNeighbour(Current, Stacked, NavDirection::Left), -1, "straight above is not to the left");
			InContext.ExpectEqual(model::FindNeighbour(Current, Stacked, NavDirection::Up), 1, "up");
			const TArray<model::RectF> Beside{ model::RectF(-120.0f, 100.0f, 100.0f, 40.0f) };
			InContext.ExpectEqual(model::FindNeighbour(Current, Beside, NavDirection::Left), 0, "left"); });
	InSuite.Add("List scroll: the first row stays inside the list", [](TestContext& InContext)
		{
			InContext.ExpectEqual(model::ClampScroll(-3, 20, 5), 0, "not above");
			InContext.ExpectEqual(model::ClampScroll(30, 20, 5), 15, "not past the end");
			InContext.ExpectEqual(model::ClampScroll(3, 4, 5), 0, "everything fits");
			const model::ListWindow Window{ model::ClipList(18, 20, 5) };
			InContext.Expect(Window.First == 15 && Window.Last == 20, "the last page");
			InContext.Expect(model::ClipList(0, 2, 5).Last == 2, "a short list"); });
	InSuite.Add("Gradient mesh: it covers the rounded rectangle and has the exact color at every stop", [](TestContext& InContext)
		{
			model::Gradient Fill;
			Fill.AddStop(model::Color(200, 0, 0));
			Fill.AddStop(model::Color(100, 0, 0));
			Fill.AddStop(model::Color(0, 0, 0));
			const model::Vec2f Half(50.0f, 20.0f);
			const auto AreaOf = [](const TArray<model::MeshVertex>& InMesh)
			{
				float Area{ 0.0f };
				for (std::size_t Index = 0; Index + 2 < InMesh.Size(); Index += 3)
				{
					const model::Vec2f &A{ InMesh[Index].Position }, &B{ InMesh[Index + 1].Position }, &C{ InMesh[Index + 2].Position };
					Area += std::abs((B.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (B.Y - A.Y)) / 2.0f;
				}
				return Area;
			};
			const TArray<model::MeshVertex> Square{ model::BuildGradientRect(Half, 0.0f, Fill) };
			InContext.ExpectNear(AreaOf(Square), 4000.0f, 0.5f, "square corners: the whole rectangle");
			bool bMiddle{ false };
			for (const model::MeshVertex& Vertex : Square)
			{
				bMiddle = bMiddle || (std::abs(Vertex.Position.Y) < 0.01f && Vertex.Tint.R == 100);
				InContext.Expect(Vertex.Position.Y < 19.9f || Vertex.Tint.R == 200, "the top edge has the first color");
			}
			InContext.Expect(bMiddle, "a vertex row at the middle stop");
			InContext.Expect(AreaOf(model::BuildGradientRect(Half, 10.0f, Fill)) < 4000.0f, "rounding cuts the corners");
			InContext.Expect(model::BuildGradientRect(Half, 4.0f, model::Gradient()).IsEmpty(), "no gradient, nothing"); });
	InSuite.Add("Nav repeat: a held direction repeats after the delay until its own release", [](TestContext& InContext)
		{
			const model::RepeatRules Rules{ 0.5f, 0.25f };
			model::NavRepeat Repeat;
			Repeat.OnEvent({ model::InputAction::UiConfirm, true });
			InContext.Expect(!Repeat.Advance(1.0f, Rules), "confirm never repeats");
			Repeat.OnEvent({ model::InputAction::UiDown, true });
			InContext.Expect(!Repeat.Advance(0.25f, Rules), "too early");
			const auto Again{ Repeat.Advance(0.25f, Rules) };
			InContext.Expect(Again && Again->Action == model::InputAction::UiDown && Again->bPressed && Again->bRepeat, "repeated");
			Repeat.OnEvent({ model::InputAction::UiUp, false });
			InContext.Expect(Repeat.Advance(0.25f, Rules).has_value(), "another direction's release changes nothing");
			Repeat.OnEvent({ model::InputAction::UiDown, false });
			InContext.Expect(!Repeat.Advance(1.0f, Rules), "released");
			Repeat.OnEvent({ model::InputAction::UiDown, true });
			Repeat.OnEvent({ model::InputAction::UiLeft, true });
			Repeat.OnEvent({ model::InputAction::UiLeft, false, 1 });
			const auto Newest{ Repeat.Advance(0.5f, Rules) };
			InContext.Expect(Newest && Newest->Action == model::InputAction::UiLeft, "the newest repeats; another slot's release is ignored"); });
	InSuite.Add("Slider: steps are counted from the minimum and stay inside the range", [](TestContext& InContext)
		{
			InContext.ExpectNear(model::SliderValueAt(0.5f, 0.0f, 100.0f, 0.0f), 50.0f, 0.001f, "free");
			InContext.ExpectNear(model::SliderValueAt(0.52f, 0.0f, 100.0f, 5.0f), 50.0f, 0.001f, "nearest step");
			InContext.ExpectNear(model::SliderValueAt(0.3f, 3.0f, 23.0f, 5.0f), 8.0f, 0.001f, "from the minimum");
			InContext.ExpectNear(model::SliderValueAt(1.0f, 0.0f, 10.0f, 4.0f), 10.0f, 0.001f, "never past the maximum");
			InContext.ExpectNear(model::SliderValueAt(-1.0f, 2.0f, 8.0f, 1.0f), 2.0f, 0.001f, "clamped");
			InContext.ExpectNear(model::SliderValueAt(0.5f, 4.0f, 4.0f, 1.0f), 4.0f, 0.001f, "empty range"); });
	InSuite.Add("Outline: it starts at the top centre, runs clockwise and closes when full", [](TestContext& InContext)
		{
			const model::Vec2f Half(100.0f, 20.0f);
			InContext.Expect(model::RoundedOutline(Half, 8.0f, 0.0f).IsEmpty(), "nothing to draw");
			const TArray<model::Vec2f> Full{ model::RoundedOutline(Half, 8.0f, 1.0f) };
			InContext.ExpectNear(Full[0].Y, 20.0f, 0.001f, "top");
			InContext.ExpectNear(Full.Back().X, 0.0f, 0.1f, "closed");
			InContext.ExpectNear(Full.Back().Y, 20.0f, 0.1f, "closed at the top");
			InContext.ExpectNear(model::RoundedOutline(Half, 8.0f, 2.0f).Back().Y, 20.0f, 0.1f, "more than a turn is one turn");
			InContext.Expect(model::RoundedOutline(Half, 8.0f, 0.75f).Back().X < -99.0f, "three quarters: the left side");
			InContext.ExpectNear(model::RoundedOutline(Half, 0.0f, 1.0f).Back().Y, 20.0f, 0.1f, "square corners close too");
			const TArray<model::Vec2f> Bottom{ model::RoundedOutline(Half, 8.0f, 0.5f) };
			InContext.ExpectNear(Bottom.Back().Y, -20.0f, 0.1f, "half way is the bottom");
			InContext.Expect(model::RoundedOutline(Half, 8.0f, 0.1f).Back().X > 0.0f, "clockwise: right first"); });
	InSuite.Add("MenuDef: what cannot be undone is confirmed by holding", [](TestContext& InContext)
		{
			for (const std::string_view Id : { ids::menus::ConfirmNewGame, ids::menus::ConfirmRemove })
			{
				const viewmodel::MenuDef* const Confirm = GameContext::Get<UiStyle>().FindMenu(Id);
				InContext.Expect(Confirm && !Confirm->Items.IsEmpty() && Confirm->Items[0].Trigger == model::ActionTrigger::Hold, "yes is held");
			} });
	InSuite.Add("MenuDef: a destructive confirmation focuses No and cancels with it", [](TestContext& InContext)
		{
						const viewmodel::MenuDef* const Confirm = GameContext::Get<UiStyle>().FindMenu(ids::menus::ConfirmNewGame);
						InContext.Expect(Confirm != nullptr && Confirm->Items.Size() == 2, "the confirmation has two buttons");
						if (!Confirm || Confirm->Items.Size() != 2)
						{
							return;
						}
						InContext.Expect(!Confirm->Items[0].bDefault && Confirm->Items[1].bDefault, "the safe answer has the focus");
						InContext.Expect(Confirm->Items[1].bCancel && !Confirm->Items[0].bCancel, "Escape presses the safe answer"); });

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
						const viewmodel::MenuDef Reread{ viewmodel::MenuDef::FromConfig(Reader.GetConfig("menu"), Settings->Id) };
						InContext.Expect(Reread.Items[static_cast<size_t>(Session.GetSelected())].Options.Size() == Found->Options.Size() + 1, "an added option is saved");
						Session.RemoveLastOption();
						InContext.Expect(!Session.IsDirty(), "removing it gives the file back"); });
}
} // namespace game::tests
