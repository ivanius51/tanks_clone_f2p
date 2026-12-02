#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/DataTests.h"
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
void AddDataTests(TestSuite& InSuite)
{
	InSuite.Add("Enums: names and unknown names are parsed", [](TestContext& InContext)
		{
						EEnemyType Kind = EEnemyType::Light;
						InContext.Expect(EnumFromName("Heavy", Kind) && Kind == EEnemyType::Heavy, "Heavy is a known class");
						InContext.Expect(!EnumFromName("Nonsense", Kind) && Kind == EEnemyType::Heavy, "an unknown class is reported and changes nothing");
						EAiType Ai = EAiType::None;
						InContext.Expect(EnumFromName("Hunter", Ai) && Ai == EAiType::Hunter, "ai type");
						InContext.Expect(!EnumFromName("None", Ai), "None is not a configurable ai");
						InContext.Expect(ParseTeam(model::JsonValue("Enemy")) == ETeam::Enemy, "team");
						InContext.Expect(ParseObjectType(model::JsonValue("Wall")) == EObjectType::Wall, "object type");
						InContext.Expect(ParseBonusType(model::JsonValue("Buff")) == EBonusType::Buff, "bonus type"); });

	InSuite.Add("Enemies: an enemy def is read from its config", [](TestContext& InContext)
		{
						const auto Full = JsonConfigNode::Parse(R"({"name":"enemy_sniper","atlas":"textures/enemies/Sniper.plist","enemy_type":"Heavy","health":3})", "test");
						const EnemyDef Sniper = EnemyCatalogLoader::ReadEnemy(*Full, "configs/objects/movables/tanks/enemies/Sniper.json");
						InContext.ExpectEqual(Sniper.Id, FPersistentString("Sniper"), "id is the file name");
						InContext.ExpectEqual(Sniper.ConfigId, FPersistentString("configs/objects/movables/tanks/enemies/Sniper.json"), "config id kept");
						InContext.ExpectEqual(Sniper.NameKey, FPersistentString("enemy_sniper"), "name read");
						InContext.ExpectEqual(Sniper.Atlas, FPersistentString("textures/enemies/Sniper.plist"), "atlas read");
						InContext.Expect(Sniper.Kind == EEnemyType::Heavy, "class read by name");

						const auto Bare = JsonConfigNode::Parse(R"({"enemy_type":"Nonsense"})", "test");
						const EnemyDef Plain = EnemyCatalogLoader::ReadEnemy(*Bare, "configs/objects/movables/tanks/enemies/Plain.json");
						InContext.ExpectEqual(Plain.NameKey, FPersistentString("Plain"), "name defaults to the id");
						InContext.Expect(Plain.Atlas.IsEmpty(), "no atlas");
						InContext.Expect(Plain.Kind == EEnemyType::Medium, "unknown class keeps the default"); });

	InSuite.Add("Tanks: a tank def is read from its config", [](TestContext& InContext)
		{
						const auto Full = JsonConfigNode::Parse(R"({
				"armor": 2, "reload_time": 0.8, "max_ammo": -1, "score": 300, "coins": 25,
				"enemy_type": "Boss", "ai": "Hunter", "buffs": ["regen"], "split_into": "cfg.enemy.Fast", "split_count": 3,
				"weapons": ["machine_gun"],
				"abilities": [{"type": "Shoot"}, {"type": "Buff", "buff": "shield", "cooldown": 8}]
			})", "test");
						const TankDef Boss = TankLoader::ReadTank(*Full);
						InContext.ExpectNear(Boss.Armor, 2.0f, 0.001f, "armor");
						InContext.ExpectNear(Boss.ReloadTime, 0.8f, 0.001f, "reload time");
						InContext.ExpectEqual(Boss.MaxAmmo, -1, "unlimited ammo");
						InContext.ExpectEqual(Boss.ScoreReward, 300, "score");
						InContext.ExpectEqual(Boss.CoinReward, 25, "coins");
						InContext.Expect(Boss.EnemyKind == EEnemyType::Boss, "enemy class");
						InContext.Expect(Boss.Ai == EAiType::Hunter, "ai");
						InContext.Expect(Boss.SplitInto == "configs/objects/movables/tanks/enemies/Fast.json" && Boss.SplitCount == 3, "splits into three");
						InContext.Expect(Boss.PermanentBuffs.Size() == 1 && Boss.PermanentBuffs[0] == "regen", "permanent buffs");
						InContext.Expect(Boss.Weapons.Size() == 1 && Boss.Weapons[0].Id == "machine_gun" && Boss.Weapons[0].BulletConfig == "configs/objects/movables/projectiles/bullet_mg.json"
							&& Boss.Weapons[0].Damage == 1 && !Boss.Weapons[0].bUsesAmmo && !Boss.Weapons[0].bLocked, "weapon read from its own config");
						InContext.Expect(Boss.Abilities.Size() == 2 && Boss.Abilities[1].Type == "Buff" && Boss.Abilities[1].BuffId == "shield", "abilities read");
						InContext.ExpectNear(Boss.Abilities[1].Cooldown, 8.0f, 0.001f, "ability cooldown");

						const auto Bare = JsonConfigNode::Parse(R"({"ai": "Nonsense"})", "test");
						const TankDef Plain = TankLoader::ReadTank(*Bare);
						InContext.ExpectNear(Plain.ReloadTime, TankDef().ReloadTime, 0.001f, "reload time default");
						InContext.ExpectEqual(Plain.MaxAmmo, TankDef().MaxAmmo, "ammo default");
						InContext.Expect(Plain.Ai == EAiType::None, "unknown ai means no ai");
						InContext.Expect(Plain.SplitInto.IsEmpty() && Plain.SplitCount == 0, "does not split");
						InContext.Expect(Plain.Weapons.Size() == 1 && Plain.Weapons[0].BulletConfig == PathOf(ids::configs::Bullet, model::ResourceKind::Config), "one default cannon");
						InContext.Expect(Plain.Abilities.Size() == 1 && Plain.Abilities[0].Type == "Shoot", "the tank just shoots"); });

	InSuite.Add("Levels: a level keeps its light and writes it back", [](TestContext& InContext)
		{
						const auto Lit = JsonConfigNode::Parse(R"({
				"rows": ["P.E", "..."], "light": { "azimuth_deg": 200, "elevation_deg": 20 },
				"enemies": {"total": 1, "max_alive": 1, "spawn_interval": 1.0, "types": ["Basic"]}
			})", "test");
						LevelData Level;
						InContext.Expect(LevelDataLoader::ReadLevel(*Lit, Level), "a lit level is read");
						InContext.Expect(Level.Extra.IsObject() && Level.Extra.Get("light").IsObject(), "the light block is kept");
						InContext.ExpectNear(Level.Extra.Get("light").GetFloat("elevation_deg", 0.0f), 20.0f, 0.001f, "elevation");
						InContext.Expect(LevelLoader::ToJson(Level).find("azimuth_deg") != std::string::npos, "the light is written back"); });

	InSuite.Add("Levels: a level is read from its config", [](TestContext& InContext)
		{
						const auto Simple = JsonConfigNode::Parse(R"({
				"name": "L1", "tileset": "desert", "rows": ["P.E", "..."],
				"enemies": {"total": 4, "max_alive": 2, "spawn_interval": 1.5, "types": ["Basic", "Fast"]}
			})", "test");
						LevelData Level;
						InContext.Expect(LevelDataLoader::ReadLevel(*Simple, Level), "simple level read");
						InContext.ExpectEqual(Level.Name, std::string("L1"), "name");
						InContext.ExpectEqual(Level.Tileset, std::string("desert"), "tileset");
						InContext.Expect(Level.Rows.Size() == 2 && Level.Rows[0] == "P.E", "rows");
						InContext.Expect(Level.EnemyIds == TArray<FPersistentString>{ FPersistentString{ "Basic" }, FPersistentString{ "Fast" } }, "enemy ids");
						InContext.Expect(Level.Waves.Size() == 1 && Level.Waves[0].MaxAlive == 2 && Level.Waves[0].Entries.Size() == 1
							&& Level.Waves[0].Entries[0].Count == 4 && Level.Waves[0].Entries[0].Spawner == tiles::EnemySpawn, "one default wave from the simple form");

						const auto Advanced = JsonConfigNode::Parse(R"({
				"rows": ["P1"],
				"spawners": {"1": {"types": ["Heavy", "Nonsense"], "exclude": ["Boss"]}, "too_long": {}},
				"waves": [{"delay": 4, "max_alive": 5, "interval": 0.5, "spawns": [{"spawner": "1", "count": 3}, {}]}]
			})", "test");
						InContext.Expect(LevelDataLoader::ReadLevel(*Advanced, Level), "advanced level read");
						InContext.Expect(Level.Spawners.Size() == 1 && Level.Spawners.Find('1') != nullptr, "only one-letter spawners");
						const SpawnRule& Rule = Level.Spawners['1'];
						InContext.Expect(Rule.Types == TArray<EEnemyType>{ EEnemyType::Heavy }, "unknown classes skipped");
						InContext.Expect(Rule.ExcludeEnemies == TArray<FPersistentString>{ FPersistentString{ "Boss" } }, "exclusions");
						InContext.Expect(Level.Waves.Size() == 1 && Level.Waves[0].Entries.Size() == 2, "one wave, two entries");
						InContext.ExpectNear(Level.Waves[0].Delay, 4.0f, 0.001f, "wave delay");
						InContext.Expect(Level.Waves[0].Entries[0].Spawner == '1' && Level.Waves[0].Entries[0].Count == 3, "spawn entry");
						InContext.Expect(Level.Waves[0].Entries[1].Spawner == tiles::EnemySpawn && Level.Waves[0].Entries[1].Count == 1, "spawn entry defaults");

						const auto NoRows = JsonConfigNode::Parse(R"({"name": "broken"})", "test");
						InContext.Expect(!LevelDataLoader::ReadLevel(*NoRows, Level), "a level without rows is rejected"); });

	InSuite.Add("Enemies: every enemy config gives a catalog entry", [](TestContext& InContext)
		{
						const auto& All = GameContext::Get<EnemyCatalog>().GetAll();
						InContext.Expect(!All.IsEmpty(), "the catalog is not empty");
						for (const EnemyDef& Def : All)
						{
							InContext.Expect(!Def.Id.IsEmpty() && Def.ConfigId.View().find(Def.Id.View()) != std::string_view::npos, "id comes from the file name: " + std::string(Def.ConfigId.View()));
						} });

	InSuite.Add("Levels: the validator accepts a good level and rejects bad ones", [](TestContext& InContext)
		{
						InContext.Expect(LevelLoader::Validate(ValidLevel()).empty(), "a level with P and E is valid");

						LevelData NoPlayer = ValidLevel();
						NoPlayer.Rows[GridRows - 1][2] = tiles::Empty;
						InContext.ExpectEqual(LevelLoader::Validate(NoPlayer), std::string("LEVEL_ERROR_PLAYER"), "no player");

						LevelData NoEnemies = ValidLevel();
						NoEnemies.Rows[0][0] = tiles::Empty;
						InContext.ExpectEqual(LevelLoader::Validate(NoEnemies), std::string("LEVEL_ERROR_ENEMY"), "no spawner");

						LevelData BadTile = ValidLevel();
						BadTile.Rows[3][3] = 'x';
						InContext.ExpectEqual(LevelLoader::Validate(BadTile), std::string("LEVEL_ERROR_TILE"), "unknown tile");

						LevelData BadSize = ValidLevel();
						BadSize.Rows[2] = "...";
						InContext.ExpectEqual(LevelLoader::Validate(BadSize), std::string("LEVEL_ERROR_SIZE"), "wrong row width");

						LevelData Wide = ValidLevel();
						for (std::string& Row : Wide.Rows)
						{
							Row += Row;
						}
						Wide.Rows.PushBack(Wide.Rows.Front());
						for (std::string& Row : Wide.Rows)
						{
							std::replace(Row.begin() + static_cast<std::ptrdiff_t>(Row.size() / 2), Row.end(), tiles::PlayerSpawn, tiles::Empty);
						}
						InContext.ExpectEqual(LevelLoader::Validate(Wide), std::string(), "a bigger map than 16x11 is valid");
						InContext.ExpectEqual(Wide.GetColumnCount(), GridColumns * 2, "columns come from the row length");
						InContext.ExpectEqual(Wide.GetRowCount(), GridRows + 1, "rows come from the row count");

						LevelData Tiny = ValidLevel();
						Tiny.Rows.Resize(2);
						InContext.ExpectEqual(LevelLoader::Validate(Tiny), std::string("LEVEL_ERROR_SIZE"), "too small a map");

						LevelData TwoPlayers = ValidLevel();
						TwoPlayers.Rows[5][5] = tiles::PlayerSpawn;
						InContext.ExpectEqual(LevelLoader::Validate(TwoPlayers), std::string("LEVEL_ERROR_PLAYER"), "two players");

						LevelData Walled = ValidLevel();
						Walled.Rows[0][1] = tiles::Stone;
						Walled.Rows[1][0] = tiles::Brick;
						InContext.Expect(LevelLoader::Validate(Walled).empty(), "brick can be shot through");
						Walled.Rows[1][0] = tiles::Stone;
						InContext.ExpectEqual(LevelLoader::Validate(Walled), std::string("LEVEL_ERROR_BLOCKED"), "a spawner shut in by stone"); });

	InSuite.Add("Music: crossfades, rotates tracks, holds intense for the minimum time", [](TestContext& InContext)
		{
						model::MusicSettings Settings;
						Settings.CalmTracks = { "c1", "c2" };
						Settings.IntenseTracks = { "i1" };
						Settings.FadeSeconds = 1.0f;
						Settings.MinIntenseSeconds = 5.0f;
						model::MusicDirector Music(Settings);
						Music.Request(model::MusicMood::Calm);
						InContext.ExpectEqual(Music.GetCurrent().Track, std::string("c1"), "first calm track");
						Music.Update(0.5f);
						InContext.ExpectNear(Music.GetCurrent().Volume, 0.5f, 0.001f, "fades in");
						Music.Request(model::MusicMood::Intense);
						InContext.ExpectEqual(Music.GetCurrent().Track, std::string("i1"), "intense track");
						InContext.ExpectEqual(Music.GetPrevious().Track, std::string("c1"), "calm fades out");
						Music.Update(1.0f);
						InContext.Expect(Music.GetPrevious().Track.empty(), "faded out track is dropped");
						Music.Request(model::MusicMood::Calm);
						InContext.Expect(Music.GetMood() == model::MusicMood::Intense, "intense holds for the minimum time");
						Music.Update(5.0f);
						InContext.ExpectEqual(Music.GetCurrent().Track, std::string("c2"), "then the next calm track");
						Music.Request(model::MusicMood::Calm, true);
						InContext.ExpectEqual(Music.GetCurrent().Track, std::string("c1"), "a new level rotates the calm track");
						Music.Request(model::MusicMood::Menu);
						InContext.Expect(Music.GetCurrent().Track.empty(), "no menu tracks: the menu is silent");
						Music.PlayTrack("level");
						Music.Request(model::MusicMood::Intense);
						InContext.ExpectEqual(Music.GetCurrent().Track, std::string("level"), "a level's own track is kept");
						Music.Request(model::MusicMood::Calm, true);
						InContext.Expect(Music.GetCurrent().Track != "level", "a new level releases it"); });

	InSuite.Add("Path: goes around stone, through a wall only when that is much shorter", [](TestContext& InContext)
		{
						model::GridPath Grid(5, 3);
						for (int Y = 0; Y < 2; ++Y)
						{
							Grid.Set({ 2, Y }, model::CellPass::Breakable);
						}
						const TArray<model::GridCell> Around = Grid.Find({ 0, 0 }, { 4, 0 }, 8);
						InContext.Expect(!Around.IsEmpty() && Around.Back() == model::GridCell{ 4, 0 }, "reaches the goal");
						InContext.Expect(std::none_of(Around.begin(), Around.end(), [&Grid](const model::GridCell& InCell) { return Grid.Get(InCell) != model::CellPass::Open; }),
							"an expensive wall is driven around");
						const TArray<model::GridCell> Through = Grid.Find({ 0, 0 }, { 4, 0 }, 1);
						InContext.ExpectEqual(static_cast<int>(Through.Size()), 4, "a cheap wall is driven through");
						Grid.Set({ 2, 2 }, model::CellPass::Blocked);
						for (int Y = 0; Y < 2; ++Y)
						{
							Grid.Set({ 2, Y }, model::CellPass::Blocked);
						}
						InContext.Expect(!Grid.IsReachable({ 0, 0 }, { 4, 0 }), "a stone line shuts the way"); });

	InSuite.Add("Levels: a wave may only use spawners that are on the map", [](TestContext& InContext)
		{
						LevelData CurrentLevel = ValidLevel();
						Wave CurrentWave;
						CurrentWave.Entries.PushBack({ '3', 2 });
						CurrentLevel.Waves.PushBack(CurrentWave);
						InContext.ExpectEqual(LevelLoader::Validate(CurrentLevel), std::string("LEVEL_ERROR_ENEMY"), "spawner 3 is not on the map");

						CurrentLevel.Rows[1][1] = '3';
						InContext.Expect(LevelLoader::Validate(CurrentLevel).empty(), "valid once the spawner 3 is placed");
						InContext.ExpectEqual(LevelLoader::GetTotalEnemies(CurrentLevel), 2, "total enemies of the waves"); });

	InSuite.Add("Levels: spawner pools follow classes, names and restrictions", [](TestContext& InContext)
		{
						const auto& Catalog = GameContext::Get<EnemyCatalog>();
						InContext.Expect(Catalog.GetAll().Size() >= 3, "the catalog has enemies");

						SpawnRule Anyone;
						InContext.ExpectEqual(LevelLoader::ResolvePool(Anyone).Size(), Catalog.GetAll().Size(), "an empty rule allows everyone");

						SpawnRule LightOnly;
						LightOnly.Types = { EEnemyType::Light };
						const auto Light = LevelLoader::ResolvePool(LightOnly);
						InContext.ExpectEqual(Light.Size(), Catalog.GetByType(EEnemyType::Light).Size(), "only the Light class");
						for (const auto& CurrentId : Light)
						{
							InContext.Expect(Catalog.Find(CurrentId) && Catalog.Find(CurrentId)->Kind == EEnemyType::Light, CurrentId + " is Light");
						}

						SpawnRule BossOnly;
						BossOnly.Enemies = { FPersistentString{ "Boss" } };
						const auto Boss = LevelLoader::ResolvePool(BossOnly);
						InContext.Expect(Boss.Size() == 1 && Boss[0] == "Boss", "a particular enemy");

						SpawnRule Restricted;
						Restricted.Types = { EEnemyType::Light, EEnemyType::Medium };
						Restricted.ExcludeEnemies = { FPersistentString{ "Basic" } };
						const auto Pool = LevelLoader::ResolvePool(Restricted);
						InContext.Expect(std::find(Pool.begin(), Pool.end(), "Basic") == Pool.end(), "an excluded enemy is not sent");
						InContext.Expect(std::find(Pool.begin(), Pool.end(), "Fast") != Pool.end(), "other enemies of the class stay");

						SpawnRule NoHeavy;
						NoHeavy.ExcludeTypes = { EEnemyType::Heavy, EEnemyType::Boss };
						for (const auto& CurrentId : LevelLoader::ResolvePool(NoHeavy))
						{
							const EEnemyType CurrentType = Catalog.Find(CurrentId)->Kind;
							InContext.Expect(CurrentType != EEnemyType::Heavy && CurrentType != EEnemyType::Boss, CurrentId + " is not an excluded class");
						} });

	InSuite.Add("Levels: the editor format lists the level and its enemies", [](TestContext& InContext)
		{
						LevelData CurrentLevel = ValidLevel();
						CurrentLevel.TotalEnemies = 9;
						const std::string Json = LevelLoader::ToJson(CurrentLevel);
						InContext.Expect(Json.find("\"total\": 9") != std::string::npos, "total enemies written");
						InContext.Expect(Json.find("\"Basic\"") != std::string::npos, "enemy ids written");
						InContext.Expect(Json.find('P') != std::string::npos, "the map is written"); });

	InSuite.Add("CampaignList: order is kept, repeats and empty ids dropped; the shipped list names every campaign level", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({"levels":["cfg.level.2","cfg.level.1","","cfg.level.2","cfg.level.10"]})", "test");
						const model::CampaignList Parsed = model::CampaignList::FromConfig(*Root);
						const TArray<std::string> Wanted = { "cfg.level.2", "cfg.level.1", "cfg.level.10" };
						InContext.Expect(Parsed.GetLevelIds() == Wanted, "order kept, repeats and empty ids dropped");
						const auto NoLevels = JsonConfigNode::Parse("{}", "test");
						InContext.Expect(model::CampaignList::FromConfig(*NoLevels).IsEmpty(), "a missing list is empty");

						const model::CampaignList Shipped = model::CampaignList::FromConfig(config_refs::GetConfig(ids::configs::Campaign));
						TArray<std::string> Listed;
						for (const std::string& Id : Shipped.GetLevelIds())
						{
							Listed.EmplaceBack(config_refs::ResolveName(Id).View());
						}
						InContext.Expect(!Listed.IsEmpty() && Listed == config_refs::ListGroup(ids::config_groups::Levels), "the shipped list has every cfg.level.N in natural order");
						InContext.ExpectEqual(LevelLoader::GetBuiltinCount(), static_cast<int>(Listed.Size()), "the loader follows the list"); });

	InSuite.Add("Data: every built-in level loads and every spawner can send someone", [](TestContext& InContext)
		{
						const int CurrentCount = LevelLoader::GetBuiltinCount();
						InContext.Expect(CurrentCount >= 1, "there are built-in levels");
						for (int Index = 0; Index < CurrentCount; ++Index)
						{
							LevelData CurrentLevel;
							const std::string CurrentId = LevelLoader::BuiltinId(Index);
							InContext.Expect(LevelLoader::Load(CurrentId, CurrentLevel), CurrentId + " loads");
							for (const auto& CurrentWave : CurrentLevel.Waves)
							{
								for (const auto& CurrentEntry : CurrentWave.Entries)
								{
									const auto Pool = LevelLoader::ResolvePool(LevelLoader::GetRule(CurrentLevel, CurrentEntry.Spawner));
									InContext.Expect(!Pool.IsEmpty(), CurrentId + ": spawner " + std::string(1, CurrentEntry.Spawner) + " has a non-empty pool");
								}
							}
						} });

	InSuite.Add("Data: every enemy config is complete and consistent", [](TestContext& InContext)
		{
						for (const auto& Enemy : GameContext::Get<EnemyCatalog>().GetAll())
						{
							const model::IConfigNode& ConfigData = GameContext::Get<ConfigReader>().GetConfig(Enemy.ConfigId);
							InContext.Expect(ConfigData.GetValueOr("health", 0) > 0, std::string(Enemy.Id.View()) + ": health > 0");
							InContext.Expect(ConfigData.GetValueOr("speed", 0.0f) > 0.0f, std::string(Enemy.Id.View()) + ": speed > 0");
							InContext.Expect(ConfigData.GetValueOr("score", 0) > 0, std::string(Enemy.Id.View()) + ": has a score reward");
							InContext.Expect(ConfigData.Has("enemy_type"), std::string(Enemy.Id.View()) + ": has an enemy_type");
							InContext.Expect(TankLoader::ReadTank(GameContext::Get<ConfigReader>().GetConfig(Enemy.ConfigId.View())).Ai != EAiType::None, std::string(Enemy.Id.View()) + ": has an ai");

							const model::IConfigNode* const Abilities = ConfigData.FindChild("abilities");
							InContext.Expect(Abilities != nullptr, std::string(Enemy.Id.View()) + ": has abilities");
							if (!Abilities)
							{
								continue;
							}
							for (std::size_t Index = 0; Index < Abilities->GetItemCount(); ++Index)
							{
								const model::IConfigNode& CurrentEntry = *Abilities->GetItem(Index);
								InContext.Expect(CreateAbility(CurrentEntry.GetValueOr("type", "")) != nullptr, std::string(Enemy.Id.View()) + ": ability type is known");
								const std::string Buff = CurrentEntry.GetValueOr("buff", "");
								InContext.Expect(Buff.empty() || GameContext::Get<BuffCatalog>().Find(Buff) != nullptr, std::string(Enemy.Id.View()) + ": buff " + Buff + " exists");
							}
						} });

	InSuite.Add("Data: upgrades are complete and affordable in order", [](TestContext& InContext)
		{
						InContext.Expect(!GameContext::Get<UpgradeManager>().GetUpgrades().IsEmpty(), "there are upgrades");
						for (const auto& Upgrade : GameContext::Get<UpgradeManager>().GetUpgrades())
						{
							InContext.Expect(!Upgrade.Modifiers.IsEmpty() || !Upgrade.AutoFireWeapon.IsEmpty() || !Upgrade.UnlockWeapon.IsEmpty() || !Upgrade.Weapon.IsEmpty(),
								std::string(Upgrade.Id.View()) + ": has an effect");
							InContext.Expect(Upgrade.Requires.IsEmpty() || GameContext::Get<UpgradeManager>().GetRequirement(Upgrade.Id.View()),
								std::string(Upgrade.Id.View()) + ": its requirement exists");
							InContext.Expect(Upgrade.MaxLevel > 0, std::string(Upgrade.Id.View()) + ": has levels");
							InContext.Expect(Upgrade.BaseCost > 0, std::string(Upgrade.Id.View()) + ": costs something");
							InContext.ExpectEqual(GameContext::Get<UpgradeManager>().GetNextCost(Upgrade.Id.View()), Upgrade.BaseCost, std::string(Upgrade.Id.View()) + ": first level costs the base price");
						} });

	InSuite.Add("FStoredString: cross-pool equality, Find without interning, and ToPool conversion", [](TestContext& InContext)
		{
						FStoredString::ClearTransientStrings();
						const std::size_t PersistentBefore = FPersistentString::GetStringCount();

						const FPersistentString PersistentKey("refactor.guard.key");
						const FTransientString TransientSame("refactor.guard.key");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "persistent pool grew by 1");
						InContext.ExpectEqual(FTransientString::GetStringCount(), std::size_t(1), "transient pool grew by 1");
						InContext.Expect(PersistentKey == TransientSame, "persistent and transient handles with same text compare equal");
						InContext.Expect(PersistentKey == "refactor.guard.key", "handle compares equal to literal");

						const FStoredString UnknownPersistent = FPersistentString::Find("refactor.guard.never_interned");
						const FTransientString UnknownTransient = FTransientString::Find("refactor.guard.never_interned");
						InContext.Expect(!UnknownPersistent.IsValid() && !UnknownTransient.IsValid(), "Find returns empty for unknown text");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "Find never grows persistent pool");
						InContext.ExpectEqual(FTransientString::GetStringCount(), std::size_t(1), "Find never grows transient pool");

						const FTransientString Converted = PersistentKey.ToPool(false);
						InContext.Expect(!Converted.IsPersistent() && Converted == PersistentKey, "ToPool(false) produces equal transient handle");

						FStoredString::ClearTransientStrings();
						InContext.ExpectEqual(FTransientString::GetStringCount(), std::size_t(0), "clearing transient pool empties only transient");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "clearing transient pool keeps persistent");
						InContext.Expect(PersistentKey == "refactor.guard.key", "persistent handle remains readable after transient flush"); });

	InSuite.Add("TMap: TKeyLike Find mutates non-const entries without interning new keys", [](TestContext& InContext)
		{
						FStoredString::ClearTransientStrings();
						const std::size_t PersistentBefore = FPersistentString::GetStringCount();

						TMap<FPersistentString, int> Map;
						Map.InsertOrAssign("alpha", 10);
						Map.InsertOrAssign(std::string("beta"), 20);
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 2, "InsertOrAssign interns inserted keys");

						// Lookup with unknown string_view / literal must not intern into the pool
						InContext.Expect(Map.Find("missing_key") == nullptr, "missing literal lookup returns nullptr");
						InContext.Expect(Map.Find(std::string_view("missing_view")) == nullptr, "missing string_view lookup returns nullptr");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 2, "failed TKeyLike lookups never grow pool");

						// Non-const Find must return mutable pointer
						int* FoundAlpha = Map.Find(std::string("alpha"));
						InContext.Expect(FoundAlpha != nullptr && *FoundAlpha == 10, "non-const Find locates existing entry");
						if (FoundAlpha)
						{
							*FoundAlpha = 99;
						}
						InContext.ExpectEqual(*Map.Find("alpha"), 99, "mutation through non-const Find persists");

						const TMap<FPersistentString, int>& ConstMap = Map;
						const int* ConstBeta = ConstMap.Find("beta");
						InContext.Expect(ConstBeta != nullptr && *ConstBeta == 20, "const Find locates existing entry"); });
	InSuite.Add("JsonValue: FPersistentString round-trips through JSON text and compares equal to String", [](TestContext& InContext)
		{
						model::JsonValue::Object Members;
						Members.InsertOrAssign("key_fstr", model::JsonValue(FPersistentString("value_one")));
						Members.InsertOrAssign("key_str", model::JsonValue(std::string("value_one")));

						const model::JsonValue Original(std::move(Members));
						InContext.Expect(*Original.GetMembers().Find("key_fstr") == *Original.GetMembers().Find("key_str"),
							"JsonValue from FPersistentString equals JsonValue from std::string");

						bool bParsedOk = false;
						const model::JsonValue Parsed = model::JsonValue::Parse(Original.ToString(), &bParsedOk);
						InContext.Expect(bParsedOk && Parsed.IsObject(), "serialized JsonValue parses back");
						InContext.Expect(Parsed == Original, "parsed JsonValue equals original with FPersistentString members"); });

	InSuite.Add("TFunction & TFunctionRef: small, large, and move-only callables behave reliably", [](TestContext& InContext)
		{
						// Inline small capture
						int Factor = 3;
						TFunction<int(int)> SmallFn = [Factor](int InValue) { return InValue * Factor; };
						InContext.Expect(static_cast<bool>(SmallFn), "small TFunction is valid");
						InContext.ExpectEqual(SmallFn(4), 12, "small TFunction invokes correctly");

						// Capture near the 64-byte ~48 inline storage limit
						std::array<int, 12> Payload{};
						Payload[0] = 7;
						Payload[11] = 5;
						TFunction<int()> LargeFn = [Payload]() { return Payload[0] + Payload[11]; };
						InContext.ExpectEqual(LargeFn(), 12, "inline-max TFunction invokes captured callable");

						TFunction<int()> MovedLargeFn = std::move(LargeFn);
						InContext.Expect(!LargeFn && static_cast<bool>(MovedLargeFn), "moving TFunction transfers ownership and clears source");
						InContext.ExpectEqual(MovedLargeFn(), 12, "moved large TFunction remains callable");

						// Move-only capture
						TUniquePtr<int> Ptr = MakeUnique<int>(42);
						TFunction<int()> MoveOnlyFn = [Held = std::move(Ptr)]() { return *Held; };
						InContext.ExpectEqual(MoveOnlyFn(), 42, "TFunction supports move-only captures");

						// TFunctionRef non-owning invocation
						int Accumulator = 0;
						auto AddToAcc = [&Accumulator](int InDelta) { Accumulator += InDelta; };
						TFunctionRef<void(int)> Ref(AddToAcc);
						Ref(15);
						Ref(27);
						InContext.ExpectEqual(Accumulator, 42, "TFunctionRef forwards mutations to caller state"); });
}
} // namespace game::tests
