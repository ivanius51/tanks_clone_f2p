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
void AddEditorTests(TestSuite& InSuite)
{
	using model::RectF;

	InSuite.Add("EditorPalette: tabs and entries come from the config, the legend and the object configs", [](TestContext& InContext)
		{
						const auto Wall{ JsonConfigNode::Parse(R"({"object_type":"Wall","texture_path":"wall_x","scale":2.0})", "wall") };
						const auto Pickup{ JsonConfigNode::Parse(R"({"object_type":"Pickup","texture_path":"bonus_x","scale":2.5})", "bonus") };
						const auto LegendNode{ JsonConfigNode::Parse(R"({"tiles":[{"tile":"X","role":"wall","config":"wall"},
				{"tile":"B","role":"pickup","config":"bonus"},{"tile":".","role":"empty"},{"tile":"P","role":"player","frame":"p","scale":3},
				{"tile":"M","role":"prop","config":"missing"}]})", "legend") };
						model::LevelLegend Legend;
						InContext.Expect(Legend.FromConfig(*LegendNode), "legend read");
						const auto Root{ JsonConfigNode::Parse(R"({"tabs":[{"id":"walls","name":"T_W"},{"id":"tools"}],
				"entries":[{"tab":"walls","tile":"X","name":"N_X"},
				{"tab":"walls","tile":"B"},
				{"tab":"tools","tile":".","icon":"erase"},
				{"tab":"units","tile":"P"},
				{"tab":"walls","tile":"QQ"},
				{"tab":"walls","tile":"Z"},
				{"tab":"walls","tile":"M"}]})", "palette") };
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
						const ConfigReader& Reader{ GameContext::Get<ConfigReader>() };
						ResourceManager& Resources{ GameContext::Get<ResourceManager>() };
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
						std::size_t FloorEntries{ 0 };
						std::size_t PointEntries{ 0 };
						for (const model::EditorPaletteEntry& Entry : Palette.GetEntries())
						{
							const model::PaletteLayer Layer{ Palette.GetTabs()[Entry.Tab].Layer };
							FloorEntries += Layer == model::PaletteLayer::Floor && Entry.Icon == model::PaletteIcon::Swatch ? 1 : 0;
							PointEntries += Layer == model::PaletteLayer::Points && Entry.Icon == model::PaletteIcon::Point ? 1 : 0;
						}
						InContext.Expect(FloorEntries == GameContext::Get<LevelLegendManager>().Get().GetGroundEntries().Size(), "the modifiers tab holds every legend ground");
						InContext.Expect(PointEntries == Palette.GetPointNames().Size(), "the points tab holds every point name");
						for (const char Tile : { tiles::Brick, tiles::Stone, tiles::Wood, tiles::PlayerSpawn, tiles::EnemySpawn, tiles::Ammo, tiles::Repair, tiles::Empty })
						{
							InContext.Expect(Palette.FindByTile(Tile) != nullptr, std::string("the palette paints '") + Tile + "'");
						} });

	InSuite.Add("LevelLegend: unknown characters, unique tiles and bad entries", [](TestContext& InContext)
		{
						const auto Node{ JsonConfigNode::Parse(R"({"tiles":[{"tile":".","role":"empty"},{"tile":"P","role":"player"},
				{"tile":"E1","role":"spawner","default":true},{"tile":"b","role":"wall","config":"cfg.b","pass":"blocked"},
				{"tile":"o","role":"wall","config":"cfg.o","pass":"breakable"},{"tile":"H","role":"wall","config":"cfg.h","unique":true},
				{"tile":"q","role":"nonsense"},{"tile":"w","role":"wall"},{"tile":"b","role":"empty"}]})", "legend") };
						model::LevelLegend Legend;
						InContext.Expect(Legend.FromConfig(*Node), "legend read");
						InContext.Expect(Legend.GetErrors().Size() == 3, "unknown role, missing config and a repeated tile are reported");
						InContext.Expect(Legend.IsKnown('b') && !Legend.IsKnown('q') && !Legend.IsKnown('w') && !Legend.IsKnown('z'), "known and unknown");
						InContext.Expect(Legend.GetDefaultSpawner() == 'E' && Legend.IsSpawner('1'), "one entry may list several characters");

						LevelData Level{ ValidLevel() };
						Level.Rows.Assign(GridRows, std::string(GridColumns, '.'));
						Level.Rows[GridRows - 1][2] = 'P';
						Level.Rows[0][0] = 'E';
						InContext.Expect(LevelLoader::Validate(Level, Legend).empty(), "a map of legend characters is valid");
						Level.Rows[3][3] = 'z';
						InContext.ExpectEqual(LevelLoader::Validate(Level, Legend), std::string("LEVEL_ERROR_TILE"), "unknown character rejected");
						Level.Rows[3][3] = 'H';
						Level.Rows[4][4] = 'H';
						InContext.ExpectEqual(LevelLoader::Validate(Level, Legend), std::string("LEVEL_ERROR_TILE"), "a unique tile twice is rejected"); });

	InSuite.Add("LevelWriter: shipped level files are in the stable layout", [](TestContext& InContext)
		{
						TArray<std::string> Ids{ config_refs::ListGroup(ids::config_groups::Levels) };
						const TArray<std::string> TestIds{ config_refs::ListGroup("cfg.test_level.") };
						Ids.Insert(Ids.end(), TestIds.begin(), TestIds.end());
						for (const std::string& Id : Ids)
						{
							LevelData Level;
							InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig(Id), Level), Id + " reads");
							std::string Text{ cocos2d::FileUtils::getInstance()->getStringFromFile(Id) };
							Text.erase(std::remove(Text.begin(), Text.end(), '\r'), Text.end());
							const std::string Written{ LevelDataLoader::WriteLevel(Level) };
							std::string FirstDifference;
							if (Text != Written)
							{
								std::size_t Position{ 0 };
								while (Position < Text.size() && Position < Written.size() && Text[Position] == Written[Position])
								{
									++Position;
								}
								const std::size_t LineStart{ Written.rfind('\n', Position == 0 ? 0 : Position - 1) };
								const std::size_t LineBegin{ LineStart == std::string::npos ? 0 : LineStart + 1 };
								FirstDifference = " (editor writes: " + Written.substr(LineBegin, Written.find('\n', LineBegin) - LineBegin) + ")";
							}
							InContext.Expect(Text == Written, Id + " is written exactly as the editor would save it" + FirstDifference);
						} });

	InSuite.Add("LevelWriter: unknown keys and fog_of_war survive, the layout is stable", [](TestContext& InContext)
		{
						const std::string Source{ R"({
				"name": "X", "rows": ["P.......", "....E..."], "future_field": { "a": [1, 2.5, "z"], "b": true },
				"fog_of_war": { "enabled": true, "vision_tiles": 4.5, "show_initial_walls": false }
			})" };
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Source, "unit_level_unknown"), "source parses");
						LevelData Level;
						const model::IConfigNode& Node{ GameContext::Get<ConfigReader>().GetConfig("unit_level_unknown") };
						InContext.Expect(LevelDataLoader::ReadLevel(Node, Level), "level reads");
						InContext.Expect(Level.Fog.bEnabled && Level.Fog.VisionTiles == 4.5f && !Level.Fog.bShowInitialWalls, "fog_of_war is read");
						InContext.Expect(Level.Extra.IsObject() && Level.Extra.Has("future_field") && !Level.Extra.Has("rows"), "only unknown keys are kept");

						const std::string Text{ LevelDataLoader::WriteLevel(Level) };
						InContext.Expect(Text.find("\"future_field\"") != std::string::npos && Text.find("2.5") != std::string::npos, "unknown key written back");
						InContext.Expect(Text.find("\"vision_tiles\": 4.5") != std::string::npos, "fog_of_war written");
						InContext.Expect(Text.find("\t\t\"P.......\",\n\t\t\"....E...\"\n") != std::string::npos, "one row per line, tabs");
						InContext.Expect(Text.find("\"name\"") < Text.find("\"rows\"") && Text.find("\"rows\"") < Text.find("\"enemies\"")
							&& Text.find("\"enemies\"") < Text.find("\"future_field\""), "stable key order, unknown keys last");

						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Text, "unit_level_unknown"), "written text parses");
						LevelData Again;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_unknown"), Again), "level reads again");
						InContext.Expect(Again.Fog == Level.Fog && Again.Extra == Level.Extra, "fog and unknown keys round-trip"); });
}
} // namespace game::tests
