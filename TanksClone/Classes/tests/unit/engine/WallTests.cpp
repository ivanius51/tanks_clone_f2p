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
