#include "tests/unit/engine/WallTests.h"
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
#include "game/objects/Pickup.h"
#include "scenes/battle/BattleDirector.h"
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
void AddWallTests(TestSuite& InSuite)
{
	InSuite.Add("Walls: a hit from below chips the bottom rows, the next one goes deeper", [](TestContext& InContext)
		{
						model::CellGrid CurrentMask(4, 1);
						InContext.ExpectEqual(CurrentMask.Chip(model::HitSide::Bottom, 0.0f, 4.0f, 2, 1), 8, "two rows of four cells");
						InContext.Expect(!CurrentMask.IsSolid(0, 0) && !CurrentMask.IsSolid(3, 1), "the bottom rows are gone");
						InContext.Expect(CurrentMask.IsSolid(0, 2) && CurrentMask.IsSolid(3, 3), "the top rows stand");
						InContext.ExpectEqual(CurrentMask.Chip(model::HitSide::Bottom, 0.0f, 4.0f, 2, 1), 8, "the next hit takes the rest");
						InContext.Expect(CurrentMask.IsEmpty(), "nothing is left"); });

	InSuite.Add("Walls: a narrow hit chips only its line; a tough cell needs several hits", [](TestContext& InContext)
		{
						model::CellGrid CurrentMask(4, 2);
						InContext.ExpectEqual(CurrentMask.Chip(model::HitSide::Left, 1.0f, 2.0f, 1, 1), 0, "a damaged cell still stands");
						InContext.Expect(CurrentMask.IsSolid(0, 1) && CurrentMask.GetCellHealth(0, 1) == 1, "the cell lost half of its health");
						InContext.ExpectEqual(CurrentMask.Chip(model::HitSide::Left, 1.0f, 2.0f, 1, 1), 1, "the second hit removes it");
						InContext.Expect(!CurrentMask.IsSolid(0, 1) && CurrentMask.IsSolid(1, 1) && CurrentMask.IsSolid(0, 0) && CurrentMask.IsSolid(0, 2), "only that cell is gone");
						CurrentMask.Chip(model::HitSide::Right, 0.0f, 0.99f, 1, 2);
						InContext.Expect(!CurrentMask.IsSolid(3, 0) && CurrentMask.IsSolid(2, 0), "a hit from the right chips the right edge"); });

	InSuite.Add("Walls: only standing cells block, and a swept bullet stops at the first of them", [](TestContext& InContext)
		{
						model::CellGrid CurrentMask(4, 1);
						CurrentMask.Chip(model::HitSide::Bottom, 0.0f, 4.0f, 2, 1);
						InContext.Expect(!CurrentMask.Overlaps(0.0f, 0.0f, 4.0f, 1.9f), "the cleared bottom half is free");
						InContext.Expect(CurrentMask.Overlaps(0.0f, 1.5f, 4.0f, 2.5f), "the top half blocks");

						float T = 0.0f;
						InContext.Expect(CurrentMask.Sweep(2.0f, -1.0f, 2.0f, 5.0f, 0.1f, T), "a bullet from below hits");
						InContext.ExpectNear(T, (2.0f - 0.1f + 1.0f) / 6.0f, 0.001f, "at the first standing row");

						model::CellGrid Column(4, 1);
						Column.Chip(model::HitSide::Bottom, 1.0f, 2.0f, 4, 1);
						InContext.Expect(!Column.Sweep(1.5f, -1.0f, 1.5f, 5.0f, 0.2f, T), "a bullet flies through a cleared column");
						InContext.Expect(Column.Sweep(2.5f, -1.0f, 2.5f, 5.0f, 0.2f, T), "but not through its neighbour"); });

	InSuite.Add("Walls: a tank fits where a shell cleared the wall; two shells destroy a brick tile", [](TestContext& InContext)
		{
						const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
						Wall* CurrentWall = CreateWall(InContext, "configs/objects/spawnables/walls/brick.json", cocos2d::Vec2(TileSize / 2, TileSize / 2));
						if (!CurrentWall)
						{
							return;
						}
						const model::RectF Box = CurrentWall->GetCollisionRect();
						InContext.ExpectNear(Box.Size.X, TileSize, 0.5f, "a brick wall is one tile wide");

						const model::RectF Shell(Box.GetMinX(), Box.GetMinY() - 2.0f, TileSize, 3.0f);
						CurrentWall->Chip(Shell, model::HitSide::Bottom, 2, 2, false);
						InContext.Expect(!CurrentWall->Blocks(CellsRect(*CurrentWall, 0.0f, 0.0f, 8.0f, 3.95f)), "the lower half is open");
						InContext.Expect(CurrentWall->Blocks(CellsRect(*CurrentWall, 1.0f, 3.0f, 7.0f, 5.0f)), "the upper half still blocks");
						InContext.Expect(!CurrentWall->IsDestroying(), "the wall still stands");

						const model::RectF Deeper(Box.GetMinX(), Box.GetMinY() + TileSize / 2 - 2.0f, TileSize, 3.0f);
						CurrentWall->Chip(Deeper, model::HitSide::Bottom, 2, 2, false);
						InContext.Expect(CurrentWall->GetMask().IsEmpty() && CurrentWall->IsDestroying(), "the second shell destroys it"); });

	InSuite.Add("Buildings: damage from any side wears one pool, the building falls at once and leaves a pickup", [](TestContext& InContext)
		{
						const std::string Config = "configs/objects/spawnables/walls/building_city_2.json";
						model::GameSession Session;
						bool bFinished = false;
						view::cocos::BattleDirector Director;
						view::cocos::BattleContext Battle;
						Battle.World = GetSandbox(InContext);
						Battle.Session = &Session;
						Battle.bFinished = &bFinished;
						Battle.bTestRun = true;
						Director.Init(Battle);
						Director.LoadDrops();
						const cocos2d::Vec2 Center(TileSize * 2.0f, TileSize * 2.0f);
						Director.SpawnBuilding(Config, Center);
						Wall* Building = nullptr;
						GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Building](Wall& InWall)
							{ Building = &InWall; });
						InContext.Expect(Building != nullptr, "the building is created");
						if (!Building)
						{
							return;
						}
						const model::RectF Box = Building->GetCollisionRect();
						InContext.ExpectNear(Box.Size.X, TileSize * 2.0f, 0.5f, "a small building is two tiles wide");
						InContext.Expect(Building->IsBuilding() && Building->GetHealth() == Building->GetMaxHealth(), "it starts at full health");
						InContext.Expect(!Building->Blocks(model::RectF(Box.GetMinX() + TileSize * 0.8f, Box.GetMinY() + TileSize * 0.8f, TileSize * 0.4f, TileSize * 0.4f)), "a tank fits inside: it is hollow");
						InContext.Expect(Building->Blocks(model::RectF(Box.GetMinX(), Box.GetMinY() + TileSize * 0.8f, TileSize * 0.1f, TileSize * 0.4f)), "the wall ring blocks");
						InContext.Expect(!Building->Blocks(model::RectF(Box.GetMinX() + TileSize * 0.6f, Box.GetMinY() + 0.5f, TileSize * 0.8f, TileSize * 0.3f)), "a tank-wide doorway is open in the bottom wall");
						InContext.Expect(Building->Blocks(model::RectF(Box.GetMinX() + TileSize * 1.5f, Box.GetMinY() + 0.5f, TileSize * 0.4f, TileSize * 0.3f)), "but the bottom wall beside the door blocks");

						int PickupsBefore = 0;
						GameContext::Get<ObjectsFactory>().ForEachObject<Pickup>([&PickupsBefore](Pickup&)
							{ ++PickupsBefore; });
						const int Full = Building->GetMaxHealth();
						const model::RectF FromBelow(Box.GetMinX() + TileSize * 0.9f, Box.GetMinY() - 2.0f, 4.0f, 3.0f);
						const model::RectF FromAbove(Box.GetMinX() + TileSize * 0.9f, Box.GetMaxY() - 1.0f, 4.0f, 3.0f);
						Building->Chip(FromBelow, model::HitSide::Bottom, 2, 1, false, 10);
						Building->Chip(FromAbove, model::HitSide::Top, 2, 1, false, 10);
						InContext.Expect(Building->GetHealth() == Full - 20, "hits from opposite sides take from the same pool");
						InContext.Expect(Full == 30, "a small building takes three 10 damage shots");
						InContext.Expect(!Building->IsDestroying(), "it still stands");
						Building->Chip(FromBelow, model::HitSide::Bottom, 2, 1, false, 10);
						InContext.Expect(Building->IsDestroying(), "the last damage makes it fall");
						int PickupsAfter = 0;
						GameContext::Get<ObjectsFactory>().ForEachObject<Pickup>([&PickupsAfter](Pickup&)
							{ ++PickupsAfter; });
						InContext.Expect(PickupsAfter == PickupsBefore + 1, "a bonus pickup lies where it stood"); });

	InSuite.Add("Walls: a shot landing near the last crumbs of a worn brick wall takes them all", [](TestContext& InContext)
		{
						const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
						Wall* CurrentWall = CreateWall(InContext, "configs/objects/spawnables/walls/brick.json", cocos2d::Vec2(TileSize / 2, TileSize / 2));
						if (!CurrentWall)
						{
							return;
						}
						const model::RectF Box = CurrentWall->GetCollisionRect();
						CurrentWall->Chip(model::RectF(Box.GetMinX(), Box.GetMinY() - 2.0f, TileSize, 3.0f), model::HitSide::Bottom, 3.5f, 2, false);
						InContext.Expect(!CurrentWall->IsDestroying() && CurrentWall->GetMask().CountSolid() > 0, "one row of crumbs is left");
						// a hand's width below the wall: it hits nothing, yet it is close enough
						const float Gap = TileSize * 0.1f;
						CurrentWall->Chip(model::RectF(Box.GetMinX(), Box.GetMinY() - Gap - 3.0f, TileSize, 3.0f), model::HitSide::Bottom, 2, 2, false);
						InContext.Expect(CurrentWall->GetMask().IsEmpty() && CurrentWall->IsDestroying(), "the crumbs went with it"); });

	InSuite.Add("Walls: without the merger a chipped wall draws each standing cell inside the tile (SD and HD)", [](TestContext& InContext)
		{
						const ETextureQuality Before = GetTextureQuality();
						for (const ETextureQuality Textures : { ETextureQuality::Sd, ETextureQuality::Hd })
						{
							ApplyTextureQualitySetting(static_cast<int>(Textures));
							CheckChippedWallCells(InContext);
						}
						ApplyTextureQualitySetting(static_cast<int>(Before)); });

	InSuite.Add("Walls: a shot between two walls chips both; stone needs a stone-breaking shot", [](TestContext& InContext)
		{
						const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
						Wall* Left = CreateWall(InContext, "configs/objects/spawnables/walls/brick.json", cocos2d::Vec2(TileSize / 2, TileSize / 2));
						Wall* Right = CreateWall(InContext, "configs/objects/spawnables/walls/brick.json", cocos2d::Vec2(TileSize * 1.5f, TileSize / 2));
						Wall* CurrentStone = CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", cocos2d::Vec2(TileSize * 3.5f, TileSize / 2));
						if (!Left || !Right || !CurrentStone)
						{
							return;
						}
						const float Cell = TileSize / 4;
						const model::RectF Between(TileSize - Cell, -2.0f, TileSize, 3.0f);
						const int LeftCells = Left->Chip(Between, model::HitSide::Bottom, 2, 2, false);
						const int RightCells = Right->Chip(Between, model::HitSide::Bottom, 2, 2, false);
						InContext.ExpectEqual(LeftCells, 8, "one column of the left wall, two cells deep");
						InContext.ExpectEqual(RightCells, 24, "three columns of the right wall");

						const model::RectF OnStone(TileSize * 3, -2.0f, TileSize, 3.0f);
						InContext.ExpectEqual(CurrentStone->Chip(OnStone, model::HitSide::Bottom, 2, 2, false), 0, "a normal shell does not chip stone");
						InContext.Expect(CurrentStone->Chip(OnStone, model::HitSide::Bottom, 2, 4, true) > 0, "a stone-breaking one does"); });
}
} // namespace game::tests
