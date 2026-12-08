#include "tests/unit/engine/EditorTests.h"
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
#include "model/combat/DamageState.h"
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
void AddEditorTests(TestSuite& InSuite)
{
	using model::RectF;

	InSuite.Add("EditorPalette: tabs and entries come from the config, the legend and the object configs", [](TestContext& InContext)
		{
						const auto Wall = JsonConfigNode::Parse(R"({"object_type":"Wall","texture_path":"wall_x","scale":2.0})", "wall");
						const auto Pickup = JsonConfigNode::Parse(R"({"object_type":"Pickup","texture_path":"bonus_x","scale":2.5})", "bonus");
						const auto LegendNode = JsonConfigNode::Parse(R"({"tiles":[{"tile":"X","role":"wall","config":"wall"},
				{"tile":"B","role":"pickup","config":"bonus"},{"tile":".","role":"empty"},{"tile":"P","role":"player","frame":"p","scale":3},
				{"tile":"M","role":"prop","config":"missing"}]})", "legend");
						model::LevelLegend Legend;
						InContext.Expect(Legend.FromConfig(*LegendNode), "legend read");
						const auto Root = JsonConfigNode::Parse(R"({"tabs":[{"id":"walls","name":"T_W"},{"id":"tools"}],
				"entries":[{"tab":"walls","tile":"X","name":"N_X"},
				{"tab":"walls","tile":"B"},
				{"tab":"tools","tile":".","icon":"erase"},
				{"tab":"units","tile":"P"},
				{"tab":"walls","tile":"QQ"},
				{"tab":"walls","tile":"Z"},
				{"tab":"walls","tile":"M"}]})", "palette");
						const auto Find = [&Wall, &Pickup](const std::string& InId) -> const model::IConfigNode*
							{
								return InId == "wall" ? Wall.Get() : (InId == "bonus" ? Pickup.Get() : nullptr);
							};

						model::EditorPalette Palette;
						InContext.Expect(Palette.FromConfig(*Root, Legend, Find), "palette read");
						InContext.Expect(Palette.GetTabs().Size() == 2, "tabs");
						InContext.Expect(Palette.GetTabs()[1].NameKey == "tools", "a tab without a name shows its id");
						InContext.Expect(Palette.GetEntries().Size() == 3, "valid entries");
						InContext.Expect(Palette.GetErrors().Size() == 4, "skipped entries are reported");
						InContext.Expect(Palette.GetEntriesOfTab(0).Size() == 2, "entries on the walls tab");

						const model::EditorPaletteEntry* const WallEntry = Palette.FindByTile('X');
						InContext.Expect(WallEntry && WallEntry->Frame == "wall_x" && WallEntry->Icon == model::PaletteIcon::TilesetFrame
							&& WallEntry->MapScale == 2.0f, "a wall takes its frame and scale from its config");
						const model::EditorPaletteEntry* const BonusEntry = Palette.FindByTile('B');
						InContext.Expect(BonusEntry && BonusEntry->Icon == model::PaletteIcon::Frame && BonusEntry->MapScale == 2.5f, "a bonus uses a shared frame");
						const model::EditorPaletteEntry* const Eraser = Palette.FindByTile('.');
						InContext.Expect(Eraser && Eraser->Icon == model::PaletteIcon::Erase, "the eraser"); });

	InSuite.Add("EditorPalette: the shipped palette paints only legend characters", [](TestContext& InContext)
		{
						const ConfigReader& Reader = GameContext::Get<ConfigReader>();
						ResourceManager& Resources = GameContext::Get<ResourceManager>();
						model::EditorPalette Palette;
						const bool bRead = Palette.FromConfig(Reader.GetConfig("configs/editor/palette.json"), GameContext::Get<LevelLegendManager>().Get(),
							[&Reader, &Resources](const std::string& InId) -> const model::IConfigNode*
							{
								const FPersistentString Path = Resources.ResolvePath(model::ResourceId(InId), model::ResourceKind::Config);
								return Reader.HasConfig(Path) ? &Reader.GetConfig(Path) : nullptr;
							});
						InContext.Expect(bRead, "configs/editor/palette.json is read");
						InContext.Expect(Palette.GetErrors().IsEmpty(), "no bad entries");
						InContext.Expect(Palette.GetTabs().Size() == 6, "walls, units, bonuses, modifiers, points, tools");
						std::size_t FloorEntries = 0;
						std::size_t PointEntries = 0;
						for (const model::EditorPaletteEntry& Entry : Palette.GetEntries())
						{
							const model::PaletteLayer Layer = Palette.GetTabs()[Entry.Tab].Layer;
							FloorEntries += Layer == model::PaletteLayer::Floor && Entry.Icon == model::PaletteIcon::Swatch ? 1 : 0;
							PointEntries += Layer == model::PaletteLayer::Points && Entry.Icon == model::PaletteIcon::Point ? 1 : 0;
						}
						InContext.Expect(FloorEntries == GameContext::Get<LevelLegendManager>().Get().GetGroundEntries().Size(), "the modifiers tab holds every legend ground");
						InContext.Expect(PointEntries == Palette.GetPointNames().Size(), "the points tab holds every point name");
						for (const char Tile : { tiles::Brick, tiles::Stone, tiles::Wood, tiles::PlayerSpawn, tiles::EnemySpawn, tiles::Ammo, tiles::Repair, tiles::Empty })
						{
							InContext.Expect(Palette.FindByTile(Tile) != nullptr, std::string("the palette paints '") + Tile + "'");
						} });

	InSuite.Add("LevelLegend: the shipped legend loads cleanly and covers every character of every level", [](TestContext& InContext)
		{
						const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
						InContext.Expect(Legend.GetErrors().IsEmpty(), "no bad legend entries");
						InContext.Expect(Legend.GetDefaultSpawner() == tiles::EnemySpawn, "the default spawner");
						InContext.Expect(Legend.IsSpawner('E') && Legend.IsSpawner('1') && Legend.IsSpawner('9') && !Legend.IsSpawner('#'), "spawners include the digits");
						for (int Index = 0; Index < LevelLoader::GetBuiltinCount(); ++Index)
						{
							LevelData Level;
							InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(Index), Level), "level loads: " + LevelLoader::BuiltinId(Index));
							InContext.Expect(!Legend.Scan(Level.Rows).bUnknownTile, "every character is in the legend: " + LevelLoader::BuiltinId(Index));
						}
						for (const model::LegendEntry& Entry : Legend.GetEntries())
						{
							InContext.Expect(Entry.Role == model::TileRole::Empty || Entry.Role == model::TileRole::Player || Entry.Role == model::TileRole::Spawner
								|| !Entry.Config.empty(), std::string("object tile has a config: ") + Entry.Tile);
						} });

	InSuite.Add("LevelLegend: unknown characters, unique tiles and bad entries", [](TestContext& InContext)
		{
						const auto Node = JsonConfigNode::Parse(R"({"tiles":[{"tile":".","role":"empty"},{"tile":"P","role":"player"},
				{"tile":"E1","role":"spawner","default":true},{"tile":"b","role":"wall","config":"cfg.b","pass":"blocked"},
				{"tile":"o","role":"wall","config":"cfg.o","pass":"breakable"},{"tile":"H","role":"wall","config":"cfg.h","unique":true},
				{"tile":"q","role":"nonsense"},{"tile":"w","role":"wall"},{"tile":"b","role":"empty"}]})", "legend");
						model::LevelLegend Legend;
						InContext.Expect(Legend.FromConfig(*Node), "legend read");
						InContext.Expect(Legend.GetErrors().Size() == 3, "unknown role, missing config and a repeated tile are reported");
						InContext.Expect(Legend.IsKnown('b') && !Legend.IsKnown('q') && !Legend.IsKnown('w') && !Legend.IsKnown('z'), "known and unknown");
						InContext.Expect(Legend.GetDefaultSpawner() == 'E' && Legend.IsSpawner('1'), "one entry may list several characters");

						LevelData Level = ValidLevel();
						Level.Rows.Assign(GridRows, std::string(GridColumns, '.'));
						Level.Rows[GridRows - 1][2] = 'P';
						Level.Rows[0][0] = 'E';
						InContext.Expect(LevelLoader::Validate(Level, Legend).empty(), "a map of legend characters is valid");
						Level.Rows[3][3] = 'z';
						InContext.ExpectEqual(LevelLoader::Validate(Level, Legend), std::string("LEVEL_ERROR_TILE"), "unknown character rejected");
						Level.Rows[3][3] = 'H';
						Level.Rows[4][4] = 'H';
						InContext.ExpectEqual(LevelLoader::Validate(Level, Legend), std::string("LEVEL_ERROR_TILE"), "a unique tile twice is rejected"); });

	InSuite.Add("LevelLegend: the path grid follows the legend's pass flags", [](TestContext& InContext)
		{
						const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
						LevelData Level = ValidLevel();
						Level.Rows[1][1] = tiles::Stone;
						Level.Rows[1][2] = tiles::Brick;
						Level.Rows[1][3] = 'H';
						Level.Rows[1][4] = 'M';
						const model::GridPath Grid = LevelLoader::BuildPathGrid(Level, Legend);
						InContext.Expect(Grid.Get({ 1, 1 }) == model::CellPass::Blocked, "stone blocks");
						InContext.Expect(Grid.Get({ 2, 1 }) == model::CellPass::Breakable && Grid.Get({ 3, 1 }) == model::CellPass::Breakable, "brick and base can be shot apart");
						InContext.Expect(Grid.Get({ 4, 1 }) == model::CellPass::Open && Grid.Get({ 0, 0 }) == model::CellPass::Open, "a mine and an empty cell are open"); });

	InSuite.Add("LevelLegend: an editor-saved level loads back unchanged", [](TestContext& InContext)
		{
						LevelData Level = ValidLevel();
						Level.Rows[2][2] = tiles::Brick;
						Level.Rows[2][3] = 'C';
						Level.Rows[2][4] = 'F';
						Level.Rows[2][5] = 'H';
						Level.Name = "ROUND_TRIP";
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(LevelLoader::ToJson(Level), "unit_round_trip"), "saved text parses");
						LevelData Loaded;
						InContext.Expect(LevelLoader::Load("unit_round_trip", Loaded), "saved level loads");
						InContext.Expect(Loaded.Rows == Level.Rows && Loaded.Name == Level.Name, "rows and name survive"); });

	InSuite.Add("LevelWriter: every shipped level survives load, write, load", [](TestContext& InContext)
		{
						TArray<std::string> Ids = config_refs::ListGroup(ids::config_groups::Levels);
						const TArray<std::string> TestIds = config_refs::ListGroup("cfg.test_level.");
						Ids.Insert(Ids.end(), TestIds.begin(), TestIds.end());
						InContext.Expect(Ids.Size() >= 6, "campaign and test levels are listed");
						for (const std::string& Id : Ids)
						{
							LevelData First;
							InContext.Expect(LevelLoader::Load(Id, First), Id + " loads");
							const std::string Text = LevelLoader::ToJson(First);
							InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Text, "unit_level_writer"), Id + " written text parses");
							LevelData Second;
							InContext.Expect(LevelLoader::Load("unit_level_writer", Second), Id + " loads again");
							InContext.Expect(First.Name == Second.Name && First.Music == Second.Music && First.Tileset == Second.Tileset, Id + " name, music, tileset");
							InContext.Expect(First.Rows == Second.Rows, Id + " rows");
							InContext.Expect(First.TotalEnemies == Second.TotalEnemies && First.MaxAlive == Second.MaxAlive
								&& First.SpawnInterval == Second.SpawnInterval && First.EnemyIds == Second.EnemyIds, Id + " simple enemies");
							InContext.Expect(First.Spawners.Size() == Second.Spawners.Size(), Id + " spawner count");
							for (const auto& Spawner : First.Spawners)
							{
								auto* const Other = Second.Spawners.Find(Spawner.Key);
								InContext.Expect(Other && Other->Types == Spawner.Value.Types && Other->Enemies == Spawner.Value.Enemies
									&& Other->ExcludeTypes == Spawner.Value.ExcludeTypes && Other->ExcludeEnemies == Spawner.Value.ExcludeEnemies, Id + " spawner rule");
							}
							InContext.Expect(First.Waves.Size() == Second.Waves.Size(), Id + " wave count");
							for (size_t Index = 0; Index < std::min(First.Waves.Size(), Second.Waves.Size()); ++Index)
							{
								const Wave& A = First.Waves[Index];
								const Wave& B = Second.Waves[Index];
								bool bSameEntries = A.Entries.Size() == B.Entries.Size();
								for (size_t Entry = 0; bSameEntries && Entry < A.Entries.Size(); ++Entry)
								{
									bSameEntries = A.Entries[Entry].Spawner == B.Entries[Entry].Spawner && A.Entries[Entry].Count == B.Entries[Entry].Count;
								}
								InContext.Expect(A.Delay == B.Delay && A.MaxAlive == B.MaxAlive && A.Interval == B.Interval && bSameEntries, Id + " wave");
							}
							InContext.Expect(First.AiFeatures == Second.AiFeatures, Id + " ai_features");
							InContext.Expect(First.Script.ToJson() == Second.Script.ToJson(), Id + " script");
							InContext.Expect(First.Fog == Second.Fog && First.Extra == Second.Extra, Id + " fog and unknown keys");
							InContext.Expect(LevelLoader::ToJson(Second) == Text, Id + " second write is identical");
						} });

	InSuite.Add("LevelWriter: shipped level files are in the stable layout", [](TestContext& InContext)
		{
						TArray<std::string> Ids = config_refs::ListGroup(ids::config_groups::Levels);
						const TArray<std::string> TestIds = config_refs::ListGroup("cfg.test_level.");
						Ids.Insert(Ids.end(), TestIds.begin(), TestIds.end());
						for (const std::string& Id : Ids)
						{
							LevelData Level;
							InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig(Id), Level), Id + " reads");
							std::string Text = cocos2d::FileUtils::getInstance()->getStringFromFile(Id);
							Text.erase(std::remove(Text.begin(), Text.end(), '\r'), Text.end());
							const std::string Written = LevelDataLoader::WriteLevel(Level);
							std::string FirstDifference;
							if (Text != Written)
							{
								std::size_t Position = 0;
								while (Position < Text.size() && Position < Written.size() && Text[Position] == Written[Position])
								{
									++Position;
								}
								const std::size_t LineStart = Written.rfind('\n', Position == 0 ? 0 : Position - 1);
								const std::size_t LineBegin = LineStart == std::string::npos ? 0 : LineStart + 1;
								FirstDifference = " (editor writes: " + Written.substr(LineBegin, Written.find('\n', LineBegin) - LineBegin) + ")";
							}
							InContext.Expect(Text == Written, Id + " is written exactly as the editor would save it" + FirstDifference);
						} });

	InSuite.Add("LevelLayers: objects and points round-trip, links resolve by name, resize crops them", [](TestContext& InContext)
		{
						const std::string Source = R"({
				"name": "X", "rows": ["P.......", "....E..."],
				"objects": [ { "config": "cfg.prop", "cell": [3, 1], "name": "crate" } ],
				"points": { "a": [4, 0], "show": [7, 1] }
			})";
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Source, "unit_level_layers"), "source parses");
						LevelData Level;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_layers"), Level), "level reads");
						InContext.ExpectEqual(static_cast<int>(Level.Layers.GetPoints().Size()), 2, "two points");
						InContext.Expect(Level.Layers.FindPoint("show") && Level.Layers.FindPoint("show")->Column == 7, "point found by name");
						InContext.Expect(Level.Extra.IsNull() || !Level.Extra.Has("points"), "points and objects are known keys");

						const std::string Text = LevelDataLoader::WriteLevel(Level);
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Text, "unit_level_layers"), "written text parses");
						LevelData Again;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_layers"), Again), "level reads again");
						InContext.ExpectEqual(static_cast<int>(Again.Layers.GetPoints().Size()), 2, "points round-trip");
						InContext.ExpectEqual(static_cast<int>(Again.Layers.GetObjects().Size()), 1, "objects round-trip");
						InContext.ExpectEqual(Again.Layers.GetObjects()[0].Name, std::string("crate"), "object name");

						const TArray<std::string> Missing = Level.Layers.FindMissingPoints({ "a", "gone", "gone" });
						InContext.Expect(Missing.Size() == 1 && Missing[0] == "gone", "a missing point is reported once");
						InContext.Expect(!Level.Layers.SetPoint("", 1, 1), "an empty point name is refused");
						Level.Layers.SetPoint("a", 0, 0);
						InContext.ExpectEqual(Level.Layers.FindPoint("a")->Column, 0, "setting an existing point moves it");
						Level.Layers.Crop(6, 2, 0, 0);
						InContext.Expect(!Level.Layers.FindPoint("show") && Level.Layers.FindPoint("a"), "a point outside the new size is dropped");
						InContext.Expect(Level.Layers.RemoveObjectAt(3, 1) && !Level.Layers.RemoveObjectAt(3, 1), "object removed by cell");
						Level.Layers.SetPoint("b", 2, 0);
						InContext.Expect(!Level.Layers.RenamePoint("b", "a") && !Level.Layers.RenamePoint("b", ""), "a taken or empty name is refused");
						InContext.Expect(Level.Layers.RenamePoint("b", "boss") && Level.Layers.FindPoint("boss") && !Level.Layers.FindPoint("b"), "a point is renamed");
						InContext.Expect(Level.Layers.FindPointAt(2, 0) && Level.Layers.FindPointAt(2, 0)->Name == "boss" && !Level.Layers.FindPointAt(5, 1), "point found by cell"); });

	InSuite.Add("GroundMap: roads speed tanks up and leave no marks, the ground key round-trips", [](TestContext& InContext)
		{
						const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
						const model::GroundEntry* const Road = Legend.FindGround('=');
						InContext.Expect(Road && Road->SpeedScale > 1.0f && !Road->bLeavesMarks, "the shipped legend has a road that is faster and leaves no marks");
						InContext.Expect(Legend.FindGround('~') && Legend.FindGround('~')->SpeedScale < 1.0f, "the shipped legend has mud that is slower");

						TArray<std::string> Ground;
						Ground.PushBack("..==");
						Ground.PushBack("~...");
						model::GroundMap Map;
						Map.Build(Ground, Legend, 4, 2);
						InContext.Expect(Map.GetEffect(2, 0).SpeedScale > 1.0f && !Map.GetEffect(2, 0).bLeavesMarks, "a road cell");
						InContext.Expect(Map.GetEffect(0, 1).SpeedScale < 1.0f, "a mud cell");
						InContext.Expect(Map.GetEffect(0, 0).SpeedScale == 1.0f && Map.GetEffect(9, 9).SpeedScale == 1.0f, "plain and outside cells have no effect");
						// world Y goes up, rows count from the top: the top row of a 2-row map is Y in [32, 64) for tile size 32
						InContext.Expect(Map.GetEffectAtWorld(80.0f, 48.0f, 32.0f).SpeedScale > 1.0f, "world position maps to the road in the top row");
						InContext.Expect(Map.GetEffectAtWorld(80.0f, 16.0f, 32.0f).SpeedScale == 1.0f, "the bottom row has no road at that column");
						const model::GroundEntry* const Water = Legend.FindGround('w');
						InContext.Expect(Water && Water->bBlocksMovement && Water->PassBuff.View() == "amphibious", "the shipped legend has water that blocks without a buff");
						TArray<std::string> WaterRow;
						WaterRow.PushBack("w.");
						model::GroundMap WaterMap;
						WaterMap.Build(WaterRow, Legend, 2, 1);
						InContext.Expect(WaterMap.GetEffect(0, 0).bBlocksMovement && !WaterMap.GetEffect(1, 0).bBlocksMovement, "a water cell blocks and a plain one does not");
						TArray<std::string> ForestRow;
						ForestRow.PushBack("f.");
						model::GroundMap ForestMap;
						ForestMap.Build(ForestRow, Legend, 2, 1);
						const model::GroundEffect Forest = ForestMap.GetEffect(0, 0);
						InContext.Expect(Forest.ConcealSightTiles > 0.0f && Forest.ConcealRevealTime > 0.0f && Forest.SpeedScale < 1.0f && Forest.ConcealOpacity < 1.0f, "forest hides the tank and still slows it");
						InContext.Expect(ForestMap.GetEffect(1, 0).ConcealSightTiles == 0.0f, "plain ground hides nothing");
						model::GroundMap Plain;
						TArray<std::string> Nothing;
						Nothing.PushBack("....");
						Plain.Build(Nothing, Legend, 4, 1);
						InContext.Expect(Plain.IsEmpty(), "a ground layer without effects is empty");

						const std::string Source = R"({ "name": "X", "rows": ["P...", "...E"], "ground": ["..==", "~..."] })";
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Source, "unit_level_ground"), "source parses");
						LevelData Level;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_ground"), Level), "level reads");
						InContext.ExpectEqual(static_cast<int>(Level.Ground.Size()), 2, "ground rows read");
						InContext.Expect(!Level.Extra.IsNull() ? !Level.Extra.Has("ground") : true, "ground is a known key");
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(LevelDataLoader::WriteLevel(Level), "unit_level_ground"), "written text parses");
						LevelData Again;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_ground"), Again), "level reads again");
						InContext.Expect(Again.Ground.Size() == 2 && Again.Ground[0] == "..==", "ground round-trips"); });

	InSuite.Add("LevelWriter: unknown keys and fog_of_war survive, the layout is stable", [](TestContext& InContext)
		{
						const std::string Source = R"({
				"name": "X", "rows": ["P.......", "....E..."], "future_field": { "a": [1, 2.5, "z"], "b": true },
				"fog_of_war": { "enabled": true, "vision_tiles": 4.5, "show_initial_walls": false }
			})";
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Source, "unit_level_unknown"), "source parses");
						LevelData Level;
						const model::IConfigNode& Node = GameContext::Get<ConfigReader>().GetConfig("unit_level_unknown");
						InContext.Expect(LevelDataLoader::ReadLevel(Node, Level), "level reads");
						InContext.Expect(Level.Fog.bEnabled && Level.Fog.VisionTiles == 4.5f && !Level.Fog.bShowInitialWalls, "fog_of_war is read");
						InContext.Expect(Level.Extra.IsObject() && Level.Extra.Has("future_field") && !Level.Extra.Has("rows"), "only unknown keys are kept");

						const std::string Text = LevelDataLoader::WriteLevel(Level);
						InContext.Expect(Text.find("\"future_field\"") != std::string::npos && Text.find("2.5") != std::string::npos, "unknown key written back");
						InContext.Expect(Text.find("\"vision_tiles\": 4.5") != std::string::npos, "fog_of_war written");
						InContext.Expect(Text.find("\t\t\"P.......\",\n\t\t\"....E...\"\n") != std::string::npos, "one row per line, tabs");
						InContext.Expect(Text.find("\"name\"") < Text.find("\"rows\"") && Text.find("\"rows\"") < Text.find("\"enemies\"")
							&& Text.find("\"enemies\"") < Text.find("\"future_field\""), "stable key order, unknown keys last");

						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Text, "unit_level_unknown"), "written text parses");
						LevelData Again;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_unknown"), Again), "level reads again");
						InContext.Expect(Again.Fog == Level.Fog && Again.Extra == Level.Extra, "fog and unknown keys round-trip"); });

	InSuite.Add("LevelWriter: saving an original keeps its pools, waves and script", [](TestContext& InContext)
		{
						bool bSawWaves = false;
						bool bSawScript = false;
						for (const std::string& Id : config_refs::ListGroup(ids::config_groups::Levels))
						{
							LevelData Level;
							InContext.Expect(LevelLoader::Load(Id, Level), Id + " loads");
							const bool bHadOwnPools = LevelLoader::HasOwnPools(Level);
							const bool bHadScript = !Level.Script.IsEmpty();
							bSawWaves = bSawWaves || bHadOwnPools;
							bSawScript = bSawScript || bHadScript;
							Level.Rows[1][1] = Level.Rows[1][1] == '.' ? '#' : '.';
							const std::string Text = LevelLoader::ToJson(Level);
							InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Text, "unit_level_edit"), Id + " edited text parses");
							LevelData Saved;
							InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_edit"), Saved), Id + " edited level reads");
							InContext.Expect(LevelLoader::HasOwnPools(Saved) == bHadOwnPools && Saved.Waves.Size() == Level.Waves.Size(), Id + " pools and waves kept");
							InContext.Expect(Saved.Script.Steps.Size() == Level.Script.Steps.Size() && Saved.Script.Actors == Level.Script.Actors && bHadScript == !Saved.Script.IsEmpty(), Id + " script kept");
						}
						InContext.Expect(bSawWaves, "a shipped level with its own pools or waves was checked"); });
}
} // namespace game::tests
