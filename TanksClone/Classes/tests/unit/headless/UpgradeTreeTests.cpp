#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/UpgradeTreeTests.h"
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
#include "model/editor/JsonTextMerge.h"
#include "model/base/ConfigPack.h"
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
#include "model/editor/JsonNumberSheet.h"
#include "tests/TestSelection.h"
#include "model/base/ConfigNode.h"
#include "model/base/ResourceId.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
void AddUpgradeTreeTests(TestSuite& InSuite)
{
	using model::Vec2f;

	InSuite.Add("Editor save: only the changed values are rewritten, the layout stays", [](TestContext& InContext)
		{
			const std::string Original{ R"({ "size": [440, 0],
  "children": [
    { "id": "title", "font": 44, "shrink": true },
    { "id": "b" }
  ] })" };
			const std::string Before{ R"({"children":[{"font":44,"id":"title","shrink":true},{"id":"b"}],"size":[440,0]})" };
			const std::string After{ R"({"children":[{"font":40,"id":"title","offset":[0,-8]},{"id":"b"}],"size":[440,0]})" };
			const std::string Expected{ R"({ "size": [440, 0],
  "children": [
    { "id": "title", "font": 40, "offset": [0, -8] },
    { "id": "b" }
  ] })" };
			InContext.Expect(model::json_text::Merge(Original, Before, After) == Expected, "changed, added and removed keys");
			InContext.Expect(model::json_text::Merge(Original, Before, Before) == Original, "no change, same text");

			const std::string Moved{ R"({"children":[{"id":"b"},{"font":44,"id":"title","shrink":true},{"id":"b"}],"size":[440,0]})" };
			const std::string Reordered{ R"({ "size": [440, 0],
  "children": [
    { "id": "b" },
    { "id": "title", "font": 44, "shrink": true },
    { "id": "b" }
  ] })" };
			InContext.Expect(model::json_text::Merge(Original, Before, Moved) == Reordered, "moved and copied items keep their text"); });

	InSuite.Add("Config pack: every kind of value comes back, damaged data gives nothing", [](TestContext& InContext)
		{
			const model::JsonValue Values{ model::JsonValue::Parse(R"({ "a": [1, -300, 2.5, true, false, null, "text", "a"], "b": { "a": 2147483647, "c": {} }, "d": [] })") };
			const std::string Data{ model::config_pack::Write({ { "configs/x.json", Values }, { "configs/y.json", Values } }) };
			const auto Read{ model::config_pack::Read(Data) };
			InContext.Expect(Read && Read->Size() == 2 && (*Read)[1].Id == "configs/y.json" && (*Read)[1].Values == Values, "round trip");
			for (std::size_t Length = 0; Length < Data.size(); ++Length)
			{
				if (model::config_pack::Read(std::string_view(Data).substr(0, Length)))
				{
					InContext.Expect(false, "a cut pack is refused");
					return;
				}
			} });

	InSuite.Add("Effects editor: the numbers of one effect are listed and rewritten in place", [](TestContext& InContext)
		{
			std::string Text{ R"({ "a": { "count": 3 }, "b": { "frames": "x", "light": { "color": [1, 2], "life": 0.2 }, "particles": [{ "size": [0.5, 1] }] } })" };
			InContext.Expect(model::json_numbers::GetEntries(Text).Size() == 2, "both effects are listed");
			const auto Numbers{ model::json_numbers::Find(Text, "b") };
			InContext.Expect(Numbers.Size() == 5, "only the numbers of the effect asked for");
			if (Numbers.Size() != 5)
			{
				return;
			}
			InContext.Expect(Numbers[1].Section == "light" && Numbers[1].Path == "color 2" && Numbers[1].Key == "color", "a number is named by its path");
			InContext.Expect(Numbers[3].Section == "particles 1" && Numbers[3].Path == "size 1", "list items are their own sections");
			model::json_numbers::Replace(Text, Numbers[2], 0.75f, false);
			InContext.Expect(Text.find("\"life\": 0.75 }") != std::string::npos, "only that number changes"); });

	InSuite.Add("Upgrade tree: a new icon rewrites only that node's icon", [](TestContext& InContext)
		{
			std::string Text{ R"({ "nodes": { "a": { "icon": "x" }, "a_more": { "icon": "y" } } })" };
			InContext.Expect(model::UpgradeTree::PatchNodeIcon(Text, "a", "flash"), "the node is found");
			InContext.Expect(Text == R"({ "nodes": { "a": { "icon": "flash" }, "a_more": { "icon": "y" } } })", "only its icon changes"); });

	InSuite.Add("Upgrade tree: a moved branch point rewrites only its numbers", [](TestContext& InContext)
		{
			std::string Text{ R"({ "branches": [ { "id": "a", "anchor": [ 1, 2 ] }, { "id": "b", "anchor": [ 3, -4 ] } ] })" };
			InContext.Expect(model::UpgradeTree::PatchBranchPoint(Text, "b", "anchor", model::Vec2f(120.0f, -7.0f)), "the point is found");
			InContext.Expect(Text == R"({ "branches": [ { "id": "a", "anchor": [ 1, 2 ] }, { "id": "b", "anchor": [ 120, -7 ] } ] })", "only its two numbers change");
			InContext.Expect(!model::UpgradeTree::PatchBranchPoint(Text, "a", "step", model::Vec2f()), "a key the branch does not have is not taken from the next"); });

	InSuite.Add("Upgrade tree: nodes sit on their branch steps and link to the parent or the tank part", [](TestContext& InContext)
		{
						model::UpgradeTree Tree;
						Tree.SetBranches({ { FPersistentString{ "gun" }, Vec2f(0.0f, 0.0f), Vec2f(10.0f, 100.0f), Vec2f(0.0f, 50.0f) },
							{ FPersistentString{ "hull" }, Vec2f(5.0f, 5.0f), Vec2f(100.0f, 0.0f), Vec2f(40.0f, 0.0f) } });
						const TArray<FPersistentString> Skipped{ Tree.Build({ { FPersistentString{ "unlock" }, FPersistentString{ "gun" }, 0, FPersistentString{} },{ FPersistentString{ "reload" }, FPersistentString{ "gun" }, 1, FPersistentString{ "unlock" } },
							{ FPersistentString{ "armor" }, FPersistentString{ "hull" }, 0, FPersistentString{ "reload" } },{ FPersistentString{ "lost" }, FPersistentString{ "nowhere" }, 0, FPersistentString{} } }) };
						InContext.ExpectEqual(Tree.GetNodeCount(), 3, "the node on an unknown branch is left out");
						InContext.ExpectEqual(static_cast<int>(Skipped.Size()), 1, "and reported");
						InContext.Expect(Tree.GetPosition(Tree.FindNode("reload")).IsNear(Vec2f(10.0f, 150.0f), 0.01f), "step 1 is one step from the anchor");
						InContext.Expect(Tree.GetLinkStart(Tree.FindNode("reload")).IsNear(Vec2f(10.0f, 100.0f), 0.01f), "a link starts at the parent on the same branch");
						InContext.Expect(Tree.GetLinkStart(Tree.FindNode("unlock")).IsNear(Vec2f(0.0f, 0.0f), 0.01f), "a first node links to its tank part");
						InContext.ExpectEqual(Tree.GetParent(Tree.FindNode("armor")), -1, "a parent on another branch draws no link");
						InContext.Expect(Tree.GetLinkStart(Tree.FindNode("armor")).IsNear(Vec2f(5.0f, 5.0f), 0.01f), "so it links to its own tank part"); });

	InSuite.Add("Upgrade tree: a side branch links its first node to the upgrade it waits for", [](TestContext& InContext)
		{
						model::UpgradeTree Tree;
						Tree.SetBranches({ { FPersistentString{ "hull" }, Vec2f(0.0f, 0.0f), Vec2f(10.0f, 10.0f), Vec2f(0.0f, 50.0f) },
							{ FPersistentString{ "side" }, Vec2f(5.0f, 5.0f), Vec2f(100.0f, 10.0f), Vec2f(50.0f, 0.0f), true } });
						Tree.Build({ { FPersistentString{ "armor" }, FPersistentString{ "hull" }, 0, FPersistentString{} },
							{ FPersistentString{ "shield" }, FPersistentString{ "side" }, 0, FPersistentString{ "armor" } } });
						InContext.Expect(Tree.GetLinkStart(Tree.FindNode("shield")).IsNear(Vec2f(10.0f, 10.0f), 0.01f), "from the parent node"); });

	InSuite.Add("Upgrade tree: arrows move the focus to the nearest node that way", [](TestContext& InContext)
		{
						using model::NodeNavigator;
						const TArray<Vec2f> Points{ { 0.0f, 0.0f },{ 0.0f, 100.0f },{ 100.0f, 10.0f },{ 60.0f, 200.0f },{ -100.0f, -5.0f } };
						InContext.ExpectEqual(NodeNavigator::FindNext(Points, {}, 0, Vec2f(0.0f, 1.0f)), 1, "up: straight above beats far and to the side");
						InContext.ExpectEqual(NodeNavigator::FindNext(Points, {}, 0, Vec2f(1.0f, 0.0f)), 2, "right");
						InContext.ExpectEqual(NodeNavigator::FindNext(Points, {}, 0, Vec2f(-1.0f, 0.0f)), 4, "left");
						InContext.ExpectEqual(NodeNavigator::FindNext(Points, {}, 4, Vec2f(0.0f, -1.0f)), 4, "nothing below: the focus stays");
						InContext.ExpectEqual(NodeNavigator::FindNext(Points, { 1, 0, 1, 1, 1 }, 0, Vec2f(0.0f, 1.0f)), 3, "hidden nodes are skipped"); });
}
} // namespace game::tests
