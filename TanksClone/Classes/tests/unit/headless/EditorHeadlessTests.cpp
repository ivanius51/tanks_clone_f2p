#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/EditorHeadlessTests.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "ports/ILogSink.h"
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
#include "model/base/ResourceStatus.h"
#include "model/base/ResourceTable.h"
#include "model/render/ScreenLayout.h"
#include "model/render/WidgetLayout.h"
#include "model/render/TextSize.h"
#include "model/physics/CellGrid.h"
#include "model/base/WorkQueue.h"
#include "services/ResourceLoadJob.h"
#include "services/ResourceManager.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "services/UpgradeManager.h"
#include "services/AchievementManager.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/HeadlessHelpers.h"
#include "tests/unit/headless/HeadlessWorld.h"

namespace game::tests
{
void AddEditorHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("LevelLegend: the shipped legend loads cleanly and covers every character of every level", [](TestContext& InContext)
		{
						const model::LevelLegend& Legend{ GameContext::Get<LevelLegendManager>().Get() };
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

	InSuite.Add("LevelLegend: the path grid follows the legend's pass flags", [](TestContext& InContext)
		{
						const model::LevelLegend& Legend{ GameContext::Get<LevelLegendManager>().Get() };
						LevelData Level{ ValidLevel() };
						Level.Rows[1][1] = tiles::Stone;
						Level.Rows[1][2] = tiles::Brick;
						Level.Rows[1][3] = 'H';
						Level.Rows[1][4] = 'M';
						const model::GridPath Grid{ LevelLoader::BuildPathGrid(Level, Legend) };
						InContext.Expect(Grid.Get({ 1, 1 }) == model::CellPass::Blocked, "stone blocks");
						InContext.Expect(Grid.Get({ 2, 1 }) == model::CellPass::Breakable && Grid.Get({ 3, 1 }) == model::CellPass::Breakable, "brick and base can be shot apart");
						InContext.Expect(Grid.Get({ 4, 1 }) == model::CellPass::Open && Grid.Get({ 0, 0 }) == model::CellPass::Open, "a mine and an empty cell are open"); });

	InSuite.Add("LevelLegend: an editor-saved level loads back unchanged", [](TestContext& InContext)
		{
						LevelData Level{ ValidLevel() };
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
						TArray<std::string> Ids{ config_refs::ListGroup(ids::config_groups::Levels) };
						const TArray<std::string> TestIds{ config_refs::ListGroup("cfg.test_level.") };
						Ids.Insert(Ids.end(), TestIds.begin(), TestIds.end());
						InContext.Expect(Ids.Size() >= 6, "campaign and test levels are listed");
						for (const std::string& Id : Ids)
						{
							LevelData First;
							InContext.Expect(LevelLoader::Load(Id, First), Id + " loads");
							const std::string Text{ LevelLoader::ToJson(First) };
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
								const Wave& A{ First.Waves[Index] };
								const Wave& B{ Second.Waves[Index] };
								bool bSameEntries{ A.Entries.Size() == B.Entries.Size() };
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

	InSuite.Add("LevelLayers: objects and points round-trip, links resolve by name, resize crops them", [](TestContext& InContext)
		{
						const std::string Source{ R"({
				"name": "X", "rows": ["P.......", "....E..."],
				"objects": [ { "config": "cfg.prop", "cell": [3, 1], "name": "crate" } ],
				"points": { "a": [4, 0], "show": [7, 1] }
			})" };
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Source, "unit_level_layers"), "source parses");
						LevelData Level;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_layers"), Level), "level reads");
						InContext.ExpectEqual(static_cast<int>(Level.Layers.GetPoints().Size()), 2, "two points");
						InContext.Expect(Level.Layers.FindPoint("show") && Level.Layers.FindPoint("show")->Column == 7, "point found by name");
						InContext.Expect(Level.Extra.IsNull() || !Level.Extra.Has("points"), "points and objects are known keys");

						const std::string Text{ LevelDataLoader::WriteLevel(Level) };
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Text, "unit_level_layers"), "written text parses");
						LevelData Again;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_layers"), Again), "level reads again");
						InContext.ExpectEqual(static_cast<int>(Again.Layers.GetPoints().Size()), 2, "points round-trip");
						InContext.ExpectEqual(static_cast<int>(Again.Layers.GetObjects().Size()), 1, "objects round-trip");
						InContext.ExpectEqual(Again.Layers.GetObjects()[0].Name, std::string("crate"), "object name");

						const TArray<std::string> Missing{ Level.Layers.FindMissingPoints({ "a", "gone", "gone" }) };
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
						const model::LevelLegend& Legend{ GameContext::Get<LevelLegendManager>().Get() };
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
						const model::GroundEffect Forest{ ForestMap.GetEffect(0, 0) };
						InContext.Expect(Forest.ConcealSightTiles > 0.0f && Forest.ConcealRevealTime > 0.0f && Forest.SpeedScale < 1.0f && Forest.ConcealOpacity < 1.0f, "forest hides the tank and still slows it");
						InContext.Expect(ForestMap.GetEffect(1, 0).ConcealSightTiles == 0.0f, "plain ground hides nothing");
						model::GroundMap Plain;
						TArray<std::string> Nothing;
						Nothing.PushBack("....");
						Plain.Build(Nothing, Legend, 4, 1);
						InContext.Expect(Plain.IsEmpty(), "a ground layer without effects is empty");

						const std::string Source{ R"({ "name": "X", "rows": ["P...", "...E"], "ground": ["..==", "~..."] })" };
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Source, "unit_level_ground"), "source parses");
						LevelData Level;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_ground"), Level), "level reads");
						InContext.ExpectEqual(static_cast<int>(Level.Ground.Size()), 2, "ground rows read");
						InContext.Expect(!Level.Extra.IsNull() ? !Level.Extra.Has("ground") : true, "ground is a known key");
						InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(LevelDataLoader::WriteLevel(Level), "unit_level_ground"), "written text parses");
						LevelData Again;
						InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_ground"), Again), "level reads again");
						InContext.Expect(Again.Ground.Size() == 2 && Again.Ground[0] == "..==", "ground round-trips"); });

	InSuite.Add("LevelWriter: saving an original keeps its pools, waves and script", [](TestContext& InContext)
		{
						bool bSawWaves{ false };
						bool bSawScript{ false };
						for (const std::string& Id : config_refs::ListGroup(ids::config_groups::Levels))
						{
							LevelData Level;
							InContext.Expect(LevelLoader::Load(Id, Level), Id + " loads");
							const bool bHadOwnPools{ LevelLoader::HasOwnPools(Level) };
							const bool bHadScript{ !Level.Script.IsEmpty() };
							bSawWaves = bSawWaves || bHadOwnPools;
							bSawScript = bSawScript || bHadScript;
							Level.Rows[1][1] = Level.Rows[1][1] == '.' ? '#' : '.';
							const std::string Text{ LevelLoader::ToJson(Level) };
							InContext.Expect(GameContext::Get<ConfigReader>().LoadConfigText(Text, "unit_level_edit"), Id + " edited text parses");
							LevelData Saved;
							InContext.Expect(LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig("unit_level_edit"), Saved), Id + " edited level reads");
							InContext.Expect(LevelLoader::HasOwnPools(Saved) == bHadOwnPools && Saved.Waves.Size() == Level.Waves.Size(), Id + " pools and waves kept");
							InContext.Expect(Saved.Script.Steps.Size() == Level.Script.Steps.Size() && Saved.Script.Actors == Level.Script.Actors && bHadScript == !Saved.Script.IsEmpty(), Id + " script kept");
						}
						InContext.Expect(bSawWaves, "a shipped level with its own pools or waves was checked"); });
}
} // namespace game::tests
