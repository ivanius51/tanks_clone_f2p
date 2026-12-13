#include "tests/unit/engine/ResourceIdTests.h"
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
#include "view/cocos/FrameLookup.h"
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
void AddResourceIdTests(TestSuite& InSuite)
{
	InSuite.Add("ResourceLoadJob: loads a set step by step and holds it until taken", [](TestContext& InContext)
		{
						ResourceManager& Manager{ GameContext::Get<ResourceManager>() };
						ResourceSet Set;
						Set.Atlases = { "atlas.tileset_desert", "atlas.no_such_atlas" };
						Set.Sounds = { "sfx.pause" };
						ResourceLoadJob Job(Set, false);
						InContext.Expect(!Job.IsFinished() && Job.GetProgress() == 0.0f, "nothing is loaded before the first step");

						float Previous{ 0.0f };
						int Steps{ 0 };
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
							ResourceHolder Taken{ Job.TakeResources() };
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
						const ResourceSet WithSounds{ Manifest.GetLevelResources(First, true) };
						InContext.ExpectEqual(WithSounds.Atlases.Size(), size_t(2), "the tileset and one enemy");
						InContext.Expect(Contains(WithSounds.Sounds, "sfx.player_shot") && Contains(WithSounds.Sounds, "sfx.enemy_explode"), "player and enemy sounds");
						InContext.Expect(!Contains(WithSounds.Sounds, "sfx.boss_explode"), "no boss sound in level 1");
						InContext.Expect(Manifest.GetLevelResources(First, false).Sounds.IsEmpty(), "no sounds when the sound is off"); });


	InSuite.Add("ResourceManager: queued loads finish by themselves as frames run (the clock driver pumps the queue)", [](TestContext& InContext)
		{
						ResourceManager& Manager{ GameContext::Get<ResourceManager>() };
						bool bDone{ false };
						Manager.ReadFileAsync(PathOf(ids::configs::PlayerTank, model::ResourceKind::Config), [&bDone](TArray<unsigned char>) { bDone = true; });
						const auto Until{ std::chrono::steady_clock::now() + std::chrono::seconds(5) };
						while (!bDone && std::chrono::steady_clock::now() < Until)
						{
							Advance(0.05f);
							std::this_thread::sleep_for(std::chrono::milliseconds(1));
						}
						InContext.Expect(bDone, "the load completes with no manual pumping"); });

	InSuite.Add("ResourceManager: a file is read on the loader thread", [](TestContext& InContext)
		{
						ResourceManager& Manager{ GameContext::Get<ResourceManager>() };
						TArray<unsigned char> Bytes;
						bool bDone{ false };
						Manager.ReadFileAsync(PathOf(ids::configs::PlayerTank, model::ResourceKind::Config), [&Bytes, &bDone](TArray<unsigned char> InBytes) { Bytes = std::move(InBytes); bDone = true; });
						const auto Until{ std::chrono::steady_clock::now() + std::chrono::seconds(5) };
						while (!bDone && std::chrono::steady_clock::now() < Until)
						{
							Manager.GetQueue().Pump();
							std::this_thread::sleep_for(std::chrono::milliseconds(1));
						}
						InContext.Expect(bDone && Bytes.Size() > 10 && Bytes[0] == '{', "the bytes of the config arrive"); });

	InSuite.Add("Atlases: an async load decodes on the worker, shares one load and unloads with the last handle", [](TestContext& InContext)
		{
						ResourceManager& Manager{ GameContext::Get<ResourceManager>() };
						const std::string Atlas{ "atlas.tileset_desert" };
						const std::string Frame{ ResourceManifest::GetTilesetFrame("desert", "ground_1") };
						InContext.Expect(!Manager.IsAtlasLoaded(Atlas), "not loaded before");

						AtlasHandle First;
						AtlasHandle Second;
						int Calls{ 0 };
						Manager.AcquireAtlasAsync(Atlas, [&](AtlasHandle InHandle) { First = std::move(InHandle); ++Calls; });
						Manager.AcquireAtlasAsync(Atlas, [&](AtlasHandle InHandle) { Second = std::move(InHandle); ++Calls; });
						InContext.Expect(!Manager.IsAtlasLoaded(Atlas), "still loading right after the request");
						const auto Until{ std::chrono::steady_clock::now() + std::chrono::seconds(10) };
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

						bool bFailed{ false };
						bool bAnswered{ false };
						Manager.AcquireAtlasAsync("atlas.no_such_atlas", [&](AtlasHandle InHandle) { bFailed = !InHandle; bAnswered = true; });
						InContext.Expect(bAnswered && bFailed, "an unknown atlas is answered at once with an empty handle"); });

	InSuite.Add("Atlases: ids resolve to shipped files and none is unused", [](TestContext& InContext)
		{
						ResourceManager& Manager{ GameContext::Get<ResourceManager>() };
						cocos2d::FileUtils* const Files = cocos2d::FileUtils::getInstance();
						const TArray<FPersistentString> Paths{ Manager.GetTable().GetPaths(model::ResourceKind::Atlas) };
						InContext.Expect(!Paths.IsEmpty(), "atlas ids are listed");
						for (const FPersistentString Path : Paths)
						{
							const std::string PathText{ Path.View() };
							InContext.Expect(Files->isFileExist(PathText), "atlas file exists: " + PathText);
						}
						const std::filesystem::path Root{ std::filesystem::path(Files->fullPathForFilename("textures/common.plist")).parent_path() };
						for (const auto& File : std::filesystem::recursive_directory_iterator(Root))
						{
							if (File.path().extension() == ".plist")
							{
								const std::string Relative{ "textures/" + std::filesystem::relative(File.path(), Root).generic_string() };
								InContext.Expect(std::find(Paths.begin(), Paths.end(), Relative) != Paths.end(), "atlas file is in the table: " + Relative);
							}
						}
						InContext.Expect(!Manager.AcquireAtlas("atlas.no_such_atlas"), "an unknown atlas gives an empty handle"); });


	InSuite.Add("Object configs: look and balance parts are merged into the object values", [](TestContext& InContext)
		{
						const model::JsonValue::Object Brick{ GameContext::Get<ObjectsFactory>().ReadValues(config_refs::ResolveId(ids::configs::WallBrick).View()) };
						InContext.Expect(DataConverter::GetString(Brick, "hit_effect", "") == "hit_brick", "hit_effect comes from the look part");
						InContext.Expect(DataConverter::GetInt(Brick, "cell_health", 0) == 2, "cell_health comes from the balance part");
						InContext.Expect(DataConverter::GetString(Brick, "texture_path", "") == "wall_brick", "the schema keys stay");
						const model::JsonValue::Object Wreck{ GameContext::Get<ObjectsFactory>().ReadValues(config_refs::ResolveId(ids::configs::TankWreck).View()) };
						InContext.Expect(DataConverter::GetFloat(Wreck, "lifetime_seconds", 0.0f) > 0.0f, "the tank wreck lifetime is balance"); });

	InSuite.Add("Config ids: every registered config exists, every config file is registered, every id inside JSON resolves", [](TestContext& InContext)
		{
						ResourceManager& Manager{ GameContext::Get<ResourceManager>() };
						const ConfigReader& Reader{ GameContext::Get<ConfigReader>() };
						const TArray<FPersistentString> RegisteredPaths{ Manager.GetTable().GetPaths(model::ResourceKind::Config) };
						for (const FPersistentString Path : RegisteredPaths)
						{
							const std::string PathText{ Path.View() };
							InContext.Expect(Reader.HasConfig(PathText), "registered config is loaded: " + PathText);
						}
						for (const FPersistentString ConfigId : Reader.GetConfigIds("configs/"))
						{
							const std::string Path{ ConfigId.View() };
							const bool bRegistry{ Path.compare(0, 18, "configs/resources/") == 0 || Path == ResourcesConfig.View() || Path == LoadingConfig.View() };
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


	InSuite.Add("ResourceManager: every id in code resolves, every file exists and none is unused", [](TestContext& InContext)
		{
						ResourceManager& Manager{ GameContext::Get<ResourceManager>() };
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
								const std::string Sample{ Files->fullPathForFilename(First) };
								const std::string Folder{ First.substr(0, First.find('/') + 1) };
								for (const auto& File : std::filesystem::directory_iterator(std::filesystem::path(Sample).parent_path()))
								{
									if (File.path().extension() == InExtension)
									{
										const std::string Relative{ Folder + File.path().filename().string() };
										InContext.Expect(std::find(Paths.begin(), Paths.end(), Relative) != Paths.end(), "file is in the table: " + Relative);
									}
								}
							};
						CheckFolder(model::ResourceKind::Sound, ".wav");
						CheckFolder(model::ResourceKind::Font, ".ttf"); });

	InSuite.Add("Sounds: a config names any sound of the resource table", [](TestContext& InContext)
		{
						ResourceManager& Manager{ GameContext::Get<ResourceManager>() };
						const auto Mod{ JsonConfigNode::Parse(R"({"sounds":{"sfx.test_laser":"sounds/pause.wav"}})", "test") };
						Manager.ApplyOverrides(*Mod);

						const auto Config{ JsonConfigNode::Parse(R"({"sound_explode":"sfx.test_laser","sound_hit":"sfx.no_such_sound",
				"weapons":[{"id":"laser","sound":"sfx.test_laser"},{"id":"quiet"}],
				"abilities":[{"type":"Buff","buff":"shield","sound":"sfx.player_shot"}]})", "test") };
						const TankDef Def{ TankLoader::ReadTank(*Config) };
						InContext.Expect(Def.ExplodeSound.IsValid() && Def.ExplodeSound.GetName() == "sfx.test_laser", "a new sound id is usable from a config");
						InContext.Expect(!Def.HitSound.IsValid() && !Def.ArmorSound.IsValid(), "an unknown or missing sound id means silence");
						InContext.Expect(Def.Weapons.Size() == 2 && Def.Weapons[0].FireSound.IsValid() && !Def.Weapons[1].FireSound.IsValid(), "weapon sounds");
						InContext.Expect(Def.Abilities.Size() == 1 && Def.Abilities[0].ActivateSound == ids::sounds::PlayerShot, "ability sound");
						InContext.Expect(PathOf(Def.ExplodeSound, model::ResourceKind::Sound) == "sounds/pause.wav", "the id resolves to its file"); });

	InSuite.Add("Sounds: shipped tanks name valid sounds", [](TestContext& InContext)
		{
						const ConfigReader& Reader{ GameContext::Get<ConfigReader>() };
						const TankDef Player{ TankLoader::ReadTank(Reader.GetConfig(PlayerTankPath())) };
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
						cocos2d::SpriteFrame* const Missing = view::cocos::FindFrame("no_such_frame");
						InContext.Expect(Missing && view::cocos::IsPlaceholder(Missing), "placeholder instead of nullptr");
						InContext.Expect(view::cocos::FindFrame("no_such_frame") == Missing, "the same placeholder");
						InContext.Expect(GameContext::Get<ResourceManager>().GetStatus().IsMissing(ResourceManager::FrameKind, "no_such_frame"), "recorded missing");
						InContext.Expect(!view::cocos::IsPlaceholder(view::cocos::FindFrame("bonus_ammo")), "a real frame is returned as is");
						InContext.Expect(GameContext::Get<ResourceManager>().GetStatus().Get(ResourceManager::FrameKind, "bonus_ammo") == model::ResourceState::Ok, "recorded ok");
						InContext.Expect(!static_cast<bool>(Manager.AcquireAtlas("atlas.no_such_atlas")), "unknown atlas");
						InContext.Expect(Manager.GetStatus().IsMissing("atlases", "atlas.no_such_atlas"), "recorded missing");
						InContext.Expect(static_cast<bool>(Manager.AcquireAtlas("atlas.enemy_boss")), "a known atlas loads");
						InContext.Expect(Manager.GetStatus().Get("atlases", "atlas.enemy_boss") == model::ResourceState::Ok, "recorded ok"); });
}


} // namespace game::tests
