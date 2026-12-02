#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/ResourceIdTests.h"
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
}
} // namespace game::tests
