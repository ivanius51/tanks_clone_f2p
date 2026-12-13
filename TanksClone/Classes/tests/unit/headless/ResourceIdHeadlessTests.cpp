#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/ResourceIdHeadlessTests.h"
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
void AddResourceIdHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("ResourceId: views a name and compares by it", [](TestContext& InContext)
		{
						constexpr model::ResourceId A{ "sfx.a" };
						InContext.Expect(A.IsValid() && !model::ResourceId().IsValid(), "an empty id is invalid");
						InContext.Expect(A == model::ResourceId("sfx.a") && A != ids::sounds::Pause, "equal by name");
						InContext.Expect(A.GetName() == "sfx.a", "the name"); });

	InSuite.Add("Handle: the last handle frees the object, copies and moves keep it", [](TestContext& InContext)
		{
						int Destroyed{ 0 };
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
							THandle<Counted> Copy{ First };
							InContext.ExpectEqual(First->GetRefCount(), 2, "a copy counts");
							THandle<Counted> Moved{ std::move(Copy) };
							InContext.Expect(!Copy && Moved && First->GetRefCount() == 2, "a move does not count twice");
						}
						InContext.Expect(Destroyed == 0 && First->GetRefCount() == 1, "still alive with one handle");
						First.Reset();
						InContext.ExpectEqual(Destroyed, 1, "freed when the last handle is released"); });


	InSuite.Add("WorkQueue: work runs on another thread, results come back in order on Pump()", [](TestContext& InContext)
		{
						model::WorkQueue Queue;
						const std::thread::id MainThread{ std::this_thread::get_id() };
						TArray<int> Results;
						bool bWorkedElsewhere{ true };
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
						const auto Until{ std::chrono::steady_clock::now() + std::chrono::seconds(5) };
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
						int Delivered{ 0 };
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


	InSuite.Add("ResourceTable: ids map to paths, overrides replace them", [](TestContext& InContext)
		{
						const auto Base{ JsonConfigNode::Parse(R"({"sounds":{"sfx.a":"sounds/a.wav"},"atlases":{"atlas.x":"textures/x.plist"}})", "test") };
						model::ResourceTable Table;
						InContext.Expect(Table.FromConfig(*Base), "a valid table is read");
						const model::ResourceEntry* const Found = Table.Find(model::ResourceId("sfx.a"));
						InContext.Expect(Found && Found->Path.View() == "sounds/a.wav" && Found->Kind == model::ResourceKind::Sound, "a sound id");
						InContext.Expect(Table.Find("sfx.missing") == nullptr, "an unknown id is not found");
						InContext.Expect(Table.GetIds(model::ResourceKind::Atlas).Size() == 1, "ids by kind");

						const auto Override{ JsonConfigNode::Parse(R"({"sounds":{"sfx.a":"mod/a.ogg","sfx.b":"mod/b.ogg"},"atlases":{"sfx.a":"bad"}})", "test") };
						InContext.ExpectEqual(Table.ApplyOverrides(*Override), std::size_t(2), "two entries change, the one of another kind is refused");
						InContext.Expect(Table.Find("sfx.a")->Path == "mod/a.ogg" && Table.Find("sfx.b") != nullptr, "override and new id");

						const auto Duplicate{ JsonConfigNode::Parse(R"({"sounds":{"x":"a"},"fonts":{"x":"b"}})", "test") };
						model::ResourceTable Bad;
						InContext.Expect(!Bad.FromConfig(*Duplicate), "an id in two sections is reported"); });

	InSuite.Add("ResourceTable: a section can be the path of another config", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(R"({"sounds":"sounds.json","fonts":"missing.json","configs":{"cfg.a":"a.json"}})", "test") };
						const auto SoundsFile{ JsonConfigNode::Parse(R"({"sounds":{"sfx.a":"a.wav"}})", "test") };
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
						const std::string Text{ R"({"count":3,"enabled":true,"items":["text",null,2.5],"nested":{"name":"config"}})" };
						InContext.Expect(Reader.LoadConfigText(Text, "variant"), "an object config loads");
						const model::JsonValue& Values{ Reader.GetObjectData("variant").Values };
						const model::JsonValue::Array& Items{ Values.Get("items").GetArray() };
						InContext.Expect(Values.Get("count").AsInt() == 3 && Values.Get("enabled").AsBool(), "number and boolean values keep their types");
						InContext.Expect(Items.Size() == 3 && Items[0].AsString() == "text" && Items[1].IsNull() && Items[2].AsDouble() == 2.5, "arrays preserve strings, null and decimals");
						InContext.Expect(Values.Get("nested").GetString("name", "") == "config", "nested objects remain readable");
						InContext.Expect(!Reader.LoadConfigText("[]", "not_object"), "a non-object root is rejected"); });


	InSuite.Add("Config groups: enemies skip non-enemy files, levels come sorted", [](TestContext& InContext)
		{
						const TArray<std::string> Enemies{ config_refs::ListGroup(ids::config_groups::Enemies) };
						InContext.Expect(std::find(Enemies.begin(), Enemies.end(), "configs/objects/movables/tanks/enemies/Sniper.json") != Enemies.end(), "Sniper is listed");
						for (const std::string& Path : Enemies)
						{
							InContext.Expect(Path.find("spawned") == std::string::npos, "not a spawnable enemy: " + Path);
						}
						const TArray<std::string> Levels{ config_refs::ListGroup(ids::config_groups::Levels) };
						InContext.Expect(Levels.Size() >= 7 && Levels.Front().find("level_1.") != std::string::npos && Levels[5].find("level_6.") != std::string::npos, "levels in order");
						InContext.Expect(config_refs::ResolveName("").IsEmpty(), "an empty name gives no path"); });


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


	InSuite.Add("ResourceManifest: global atlases and tilesets come from the referenced file", [](TestContext& InContext)
		{
						const ResourceManifest Manifest;
						InContext.Expect(Manifest.GetGlobalAtlases().Size() == 10, "ten global atlases (six input prompt families, common, player, abilities, decor)");
						InContext.Expect(!Manifest.GetTilesetAtlas("desert").empty(), "tilesets are read"); });
}
} // namespace game::tests
