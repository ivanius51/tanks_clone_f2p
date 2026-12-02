#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/MovementTests.h"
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
void AddMovementTests(TestSuite& InSuite)
{
	InSuite.Add("Weapons: a held trigger fires the cannon once, until auto-fire is bought for it", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!CurrentTank || !CurrentTank->SelectWeapon(0))
						{
							return;
						}
						const int StartAmmo = CurrentTank->GetAmmo();
						InContext.Expect(!CurrentTank->CanAutoFire(), "the cannon does not auto-fire by default");
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::StartFiring));
						Advance(CurrentTank->GetReloadRemaining() * 3.0f);
						InContext.ExpectEqual(CurrentTank->GetAmmo(), StartAmmo - 1, "one shell for one press");
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::StopFiring));

						InContext.Expect(CurrentTank->EnableAutoFire("cannon") && CurrentTank->CanAutoFire(), "the upgrade turns auto-fire on");
						InContext.Expect(!CurrentTank->EnableAutoFire("no_such_gun"), "an unknown weapon is reported"); });

	InSuite.Add("Weapons: the auto-fire upgrade reaches the tank from the shop", [](TestContext& InContext)
		{
						const auto& Upgrades = GameContext::Get<UpgradeManager>().GetUpgrades();
						const bool bHasCannonUpgrade = std::any_of(Upgrades.begin(), Upgrades.end(), [](const UpgradeDef& InUpgrade)
							{
								return InUpgrade.Id == "auto_fire_cannon" && InUpgrade.AutoFireWeapon == "cannon" && InUpgrade.MaxLevel == 1;
							});
						InContext.Expect(bHasCannonUpgrade, "auto_fire_cannon is a one-level upgrade for the cannon"); });

	InSuite.Add("Weapons: a held trigger keeps an auto-fire gun firing each time it is ready, until released", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->EnableAutoFire("cannon");
						const int StartAmmo = CurrentTank->GetAmmo();
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::StartFiring));
						InContext.Expect(CurrentTank->IsTriggerHeld() && CurrentTank->GetAmmo() == StartAmmo - 1, "the first shell leaves at once");

						const float Reload = CurrentTank->GetReloadRemaining();
						Advance(Reload * 2.5f);
						InContext.Expect(CurrentTank->GetAmmo() <= StartAmmo - 3, "more shells follow while the trigger is held");

						CurrentTank->OnCommandReceived(GameCommand(ECommandType::StopFiring));
						const int AfterRelease = CurrentTank->GetAmmo();
						Advance(Reload * 2.5f);
						InContext.Expect(!CurrentTank->IsTriggerHeld() && CurrentTank->GetAmmo() == AfterRelease, "no more shots after the release"); });

	InSuite.Add("Movement: two tanks stuck inside each other can drive apart, but not deeper in", [](TestContext& InContext)
		{
						const cocos2d::Vec2 Center(TileSize * 4.5f, TileSize * 4.5f);
						Tank* First = CreateTankAt(InContext, PlayerTankPath(), Center);
						Tank* Second = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", Center + cocos2d::Vec2(10.0f, 0.0f));
						if (!First || !Second)
						{
							return;
						}
						InContext.Expect(OverlapArea(*First, *Second) > 0.0f, "they overlap at the start");
						InContext.Expect(First->CanMoveTo(Center - cocos2d::Vec2(8.0f, 0.0f)), "a step away from the other tank is allowed");
						InContext.Expect(!First->CanMoveTo(Center + cocos2d::Vec2(8.0f, 0.0f)), "a step deeper into it is not");

						Tank* Third = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", Center - cocos2d::Vec2(TileSize, 0.0f));
						InContext.Expect(Third && !Third->CanMoveTo(Center - cocos2d::Vec2(TileSize - 16.0f, 0.0f)), "a free tank still cannot drive into another"); });

	InSuite.Add("Movement: tanks inside each other separate by themselves, but not into a wall", [](TestContext& InContext)
		{
						const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
						const cocos2d::Vec2 Center(TileSize * 4.5f, TileSize * 4.5f);
						Tank* First = CreateTankAt(InContext, PlayerTankPath(), Center);
						Tank* Second = CreateTankAt(InContext, PlayerTankPath(), Center);
						Wall* CurrentWall = CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", Center + cocos2d::Vec2(TileSize, 0.0f));
						if (!First || !Second || !CurrentWall)
						{
							return;
						}
						InContext.Expect(OverlapArea(*First, *Second) > 0.0f, "they start on the same spot");
						Advance(1.0f);
						InContext.ExpectEqual(OverlapArea(*First, *Second), 0.0f, "they no longer overlap");
						InContext.Expect(!CurrentWall->Blocks(First->GetCollisionRect()) && !CurrentWall->Blocks(Second->GetCollisionRect()), "none was pushed into the wall"); });

	InSuite.Add("Movement: turning never moves the tank sideways, not even towards the grid", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f + 20.0f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						Advance(0.3f);
						const float StartX = CurrentTank->GetPositionVec2().x;

						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveForward));
						Advance(1.0f);
						InContext.ExpectNear(CurrentTank->GetPositionVec2().x, StartX, 0.01f, "the same column after the turn and a second of driving");
						InContext.Expect(CurrentTank->GetPositionVec2().y > TileSize * 5.5f, "it drove ahead");
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::Stop)); });

	// Stone at columns 3 and 5 of row 6 leaves a one-tile gap at column 4; the tank comes from below.
	auto GapTest = [](TestContext& InContext, const float InOffset) -> float
	{
		const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
		CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", cocos2d::Vec2(TileSize * 3.5f, TileSize * 6.5f));
		CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", cocos2d::Vec2(TileSize * 5.5f, TileSize * 6.5f));
		Tank* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f + InOffset, TileSize * 4.5f));
		if (!CurrentTank)
		{
			return 0.0f;
		}
		CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveForward));
		Advance(1.5f);
		CurrentTank->OnCommandReceived(GameCommand(ECommandType::Stop));
		return CurrentTank->GetPositionVec2().y;
	};

	InSuite.Add("Movement: a tank catching the corner of a gap slides into it", [GapTest](TestContext& InContext)
		{
						const float Y = GapTest(InContext, 14.0f);
						InContext.Expect(Y > TileSize * 7.5f, "it got through the one-tile gap (y " + std::to_string(static_cast<int>(Y)) + ")"); });

	InSuite.Add("Movement: a tank mostly against a wall does not slide, it stops", [GapTest](TestContext& InContext)
		{
						const float Y = GapTest(InContext, 30.0f);
						InContext.Expect(Y < TileSize * 6.0f, "it stopped below the wall (y " + std::to_string(static_cast<int>(Y)) + ")"); });

	InSuite.Add("Spawning: an enemy never appears inside another one", [](TestContext& InContext)
		{
						LevelData CurrentLevel = LevelLoader::CreateEmpty();
						CurrentLevel.Rows[GridRows - 1][0] = tiles::PlayerSpawn;
						CurrentLevel.Rows[0][0] = tiles::EnemySpawn;
						CurrentLevel.EnemyIds = { FPersistentString{ "Heavy" } };
						Wave CurrentWave;
						CurrentWave.Delay = 0.0f;
						CurrentWave.Interval = 0.0f;
						CurrentWave.MaxAlive = 3;
						CurrentWave.Entries.PushBack({ tiles::EnemySpawn, 3 });
						CurrentLevel.Waves.PushBack(CurrentWave);

						const cocos2d::Vec2 Point(TileSize / 2, (GridRows - 0.5f) * TileSize);
						EnemySpawner CurrentSpawner(InContext.GetSandbox(), cocos2d::Rect(0, 0, GridColumns * TileSize, GridRows * TileSize), CurrentLevel, { { tiles::EnemySpawn,{ Point } } });
						TArray<Tank*> CurrentEnemies;
						CurrentSpawner.OnSpawned = [&CurrentEnemies](Tank& InTank) { CurrentEnemies.PushBack(&InTank); };
						for (int CurrentFrame = 0; CurrentFrame < 60; ++CurrentFrame)
						{
							CurrentSpawner.Update(FrameTime);
							Advance(FrameTime);
						}

						for (size_t Index = 0; Index < CurrentEnemies.Size(); ++Index)
						{
							for (size_t InnerIndex = Index + 1; InnerIndex < CurrentEnemies.Size(); ++InnerIndex)
							{
								InContext.Expect(OverlapArea(*CurrentEnemies[Index], *CurrentEnemies[InnerIndex]) <= 0.0f, "enemies " + std::to_string(Index) + " and " + std::to_string(InnerIndex) + " do not overlap");
							}
						}
						InContext.Expect(!CurrentEnemies.IsEmpty(), "an enemy appeared");
						InContext.Note(std::to_string(CurrentEnemies.Size()) + " enemies appeared in one second from one point");
						// Spawn flashes still running would call the spawner after this test.
						InContext.GetSandbox()->stopAllActions(); });

	InSuite.Add("Display: map scale options and the window size for a screen", [](TestContext& InContext)
		{
						InContext.ExpectEqual(NextMapScale(0), 100, "auto -> 100");
						InContext.ExpectEqual(NextMapScale(100), 140, "100 -> 140");
						InContext.ExpectEqual(NextMapScale(140), 150, "140 -> 150");
						InContext.ExpectEqual(NextMapScale(200), 0, "200 -> auto");
						const PixelSize Design = { 1024, 864 };
						const PixelSize Screen = { 1920, 1040 };
						const PixelSize Window = ComputeWindowSize(Design, Screen);
						InContext.Expect(Window.Height < Screen.Height && Window.Height > 864, "the window fills most of the screen");
						InContext.ExpectNear(static_cast<float>(Window.Width) / Window.Height, 1024.0f / 864.0f, 0.01f, "the proportions are kept"); });

	InSuite.Add("VisibilityMap: no fog shows everything, fog shows the square around the viewer", [](TestContext& InContext)
		{
						using model::CellRect;
						using model::VisibilityMap;
						VisibilityMap Open(16, 11, false, 2.0f);
						InContext.Expect(Open.IsCellVisible(15, 10) && Open.IsAreaVisible({ 3, 3, 3, 3 }), "without fog all cells are visible");

						VisibilityMap Fogged(16, 11, true, 2.0f);
						Fogged.SetViewer({ 8.5f, 5.5f });
						InContext.Expect(Fogged.IsCellVisible(8, 5), "the viewer's own cell");
						InContext.Expect(Fogged.IsCellVisible(6, 3) && Fogged.IsCellVisible(10, 7), "the square's corners are visible");
						InContext.Expect(!Fogged.IsCellVisible(5, 5) && !Fogged.IsCellVisible(11, 5) && !Fogged.IsCellVisible(8, 8) && !Fogged.IsCellVisible(8, 2), "one cell further is fogged");
						InContext.Expect(Fogged.IsAreaVisible({ 4, 5, 6, 5 }), "a wide object shows when one of its cells is visible");
						InContext.Expect(!Fogged.IsAreaVisible({ 0, 0, 4, 10 }) && !Fogged.IsAreaVisible(CellRect()), "a fogged or empty area does not");

						const CellRect Draw = Fogged.GetDrawRect({ 0, 0, 15, 10 });
						InContext.Expect(Draw.MinX == 6 && Draw.MaxX == 10 && Draw.MinY == 3 && Draw.MaxY == 7, "the draw rect is the vision square");
						Fogged.SetViewer({ 0.5f, 0.5f });
						const CellRect Corner = Fogged.GetDrawRect({ 0, 0, 15, 10 });
						InContext.Expect(Corner.MinX == 0 && Corner.MinY == 0 && Corner.MaxX == 2 && Corner.MaxY == 2, "cut to the map at its corner");
						const CellRect CameraCut = Open.GetDrawRect({ -3, 2, 20, 4 });
						InContext.Expect(CameraCut.MinX == 0 && CameraCut.MaxX == 15 && CameraCut.MinY == 2 && CameraCut.MaxY == 4, "without fog the camera rect is cut to the map"); });

	InSuite.Add("MapCamera: the scale covers the view or follows the percent, the map is centred or follows the focus", [](TestContext& InContext)
		{
						using model::MapCamera;
						using model::Vec2f;
						const Vec2f Map = { 1000.0f, 800.0f };
						const Vec2f View = { 500.0f, 400.0f };
						InContext.ExpectNear(MapCamera::ComputeScale(0, Map, View), 0.5f, 0.0001f, "auto is the largest scale that still shows the whole map");
						InContext.ExpectNear(MapCamera::ComputeScale(30, Map, View), 0.5f, 0.0001f, "a percent too small to show the whole map is raised to the fit scale");
						InContext.ExpectNear(MapCamera::ComputeScale(0, Map, { 2000.0f, 800.0f }), 1.0f, 0.0001f, "a wide view keeps the whole map height, the sides are borders");
						InContext.ExpectNear(MapCamera::ComputeScale(0, Map, { 500.0f, 1600.0f }), 0.5f, 0.0001f, "a tall view keeps the whole map width");
						InContext.ExpectNear(MapCamera::ComputeScale(0, { 0.0f, 0.0f }, View), 1.0f, 0.0001f, "an empty map keeps a neutral scale");
						InContext.ExpectNear(MapCamera::ComputeScale(150, Map, View), 1.5f, 0.0001f, "a percent is the map's own size times it");
						InContext.ExpectNear(MapCamera::ComputeFitScale(Map, { 2000.0f, 800.0f }), 1.0f, 0.0001f, "a fitted wide view shows the whole map height");
						InContext.ExpectNear(MapCamera::ComputeFitScale(Map, { 500.0f, 1600.0f }), 0.5f, 0.0001f, "a fitted tall view shows the whole map width");
						const Vec2f Centred = MapCamera::ComputeOffset({ 10.0f, 10.0f }, 0.5f, Map, View);
						InContext.Expect(Centred.X == 0.0f && Centred.Y == 0.0f, "a map that fits needs no offset");
						const Vec2f Small = MapCamera::ComputeOffset({ 0.0f, 0.0f }, 0.25f, Map, View);
						InContext.Expect(Small.X == 125.0f && Small.Y == 100.0f, "a map smaller than the view is centred");
						const Vec2f Middle = MapCamera::ComputeOffset({ 500.0f, 400.0f }, 1.0f, Map, View);
						InContext.Expect(Middle.X == -250.0f && Middle.Y == -200.0f, "a bigger map keeps the focus in the middle");
						const Vec2f Corner = MapCamera::ComputeOffset({ 0.0f, 0.0f }, 1.0f, Map, View);
						InContext.Expect(Corner.X == 0.0f && Corner.Y == 0.0f, "and stops at the top-left edge");
						const Vec2f Far = MapCamera::ComputeOffset({ 1000.0f, 800.0f }, 1.0f, Map, View);
						InContext.Expect(Far.X == -500.0f && Far.Y == -400.0f, "and at the bottom-right edge"); });

	InSuite.Add("Display: the display settings survive saving and loading the profile", [](TestContext& InContext)
		{
						auto& Manager = GameContext::Get<ProfileManager>();
						const PlayerProfile Saved = Manager.Get();
						auto& CurrentProfile = Manager.Get();
						CurrentProfile.bVerticalSync = false;
						CurrentProfile.CurrentWindowMode = EWindowMode::Borderless;
						CurrentProfile.MapScale = 150;
						CurrentProfile.ArtStyle = static_cast<int32>(EArtStyle::Classic);
						CurrentProfile.EffectsVolume = 40;
						CurrentProfile.WindowPosition = PixelPoint{ -1200, 35 };
						Manager.Save();
						CurrentProfile = PlayerProfile();
						Manager.Load();
						InContext.Expect(!Manager.Get().bVerticalSync, "vertical sync");
						InContext.Expect(Manager.Get().CurrentWindowMode == EWindowMode::Borderless, "window mode");
						InContext.ExpectEqual(Manager.Get().MapScale, 150, "map scale");
						InContext.ExpectEqual(Manager.Get().ArtStyle, static_cast<int32>(EArtStyle::Classic), "art style");
						InContext.ExpectEqual(Manager.Get().EffectsVolume, 40, "effects volume");
						InContext.Expect(Manager.Get().WindowPosition.Has(), "the window position is kept");
						if (Manager.Get().WindowPosition)
						{
							InContext.ExpectEqual(Manager.Get().WindowPosition.Get().X, -1200, "window x (a screen on the left)");
							InContext.ExpectEqual(Manager.Get().WindowPosition.Get().Y, 35, "window y");
						}
						Manager.Get().WindowPosition.Reset();
						Manager.Save();
						Manager.Load();
						InContext.Expect(!Manager.Get().WindowPosition.Has(), "no saved position means centred");
						Manager.Get() = Saved;
						Manager.Save(); });

	InSuite.Add("Display: a saved window position is kept on the screen", [](TestContext& InContext)
		{
						const PixelRect Work = { 0, 0, 1920, 1040 };
						const PixelSize Window = { 1040, 900 };
						const PixelPoint Inside = KeepWindowInArea({ 100, 50 }, Window, Work);
						InContext.Expect(Inside.X == 100 && Inside.Y == 50, "a place inside the screen is kept");
						const PixelPoint Right = KeepWindowInArea({ 1500, 600 }, Window, Work);
						InContext.Expect(Right.X == 880 && Right.Y == 140, "a window out over the edge is moved back in");
						const PixelPoint Left = KeepWindowInArea({ -300, -20 }, Window, Work);
						InContext.Expect(Left.X == 0 && Left.Y == 0, "and over the left and top edges");
						const PixelPoint Second = KeepWindowInArea({ -1800, 100 }, Window, { -1920, 0, 0, 1040 });
						InContext.Expect(Second.X == -1800 && Second.Y == 100, "a screen on the left (negative coordinates)");
						const PixelPoint Huge = KeepWindowInArea({ 400, 300 }, { 2500, 1200 }, Work);
						InContext.Expect(Huge.X == 0 && Huge.Y == 0, "a window bigger than the screen keeps its corner on it"); });

	InSuite.Add("Display: HD textures map to their folder", [](TestContext& InContext)
		{
						const TextureQualityConfig& Config = GetTextureQualityConfig();
						InContext.Expect(Config.HdScale > 1.0f, "the HD set is bigger");
						InContext.ExpectEqual(MapAtlasPath("textures/player.plist", false, Config), std::string("textures/player.plist"), "SD keeps the path");
						InContext.ExpectEqual(MapAtlasPath("textures/enemies/Basic.plist", true, Config), Config.HdFolder + "enemies/Basic.plist", "HD maps the path");
						InContext.ExpectEqual(MapAtlasPath("other/x.plist", true, Config), std::string("other/x.plist"), "a path outside the SD folder is kept");
						for (const std::string& Atlas : GameContext::Get<ResourceManifest>().GetGlobalAtlases())
						{
							InContext.Expect(cocos2d::FileUtils::getInstance()->isFileExist(MapAtlasPath(PathOf(model::ResourceId(Atlas), model::ResourceKind::Atlas), true, Config)), "an HD atlas for " + Atlas);
						} });

	InSuite.Add("Display: switching HD and SD reloads the atlases, sprites keep their size", [](TestContext& InContext)
		{
						const bool bWasHd = IsHdTextures();
						const std::string Atlas = "atlas.player";
						const std::string AtlasFile = "textures/player.plist";
						const std::string Frame = "player_tank";

						ApplyHdTextures(false);
						InContext.ExpectNear(cocos2d::Director::getInstance()->getContentScaleFactor(), GetTextureQualityConfig().ContentScale, 0.001f, "SD: content scale stays fixed");
						InContext.ExpectEqual(GameContext::Get<ResourceManager>().GetAtlasLoadedPath(Atlas), AtlasFile, "SD atlas loaded");
						cocos2d::SpriteFrame* SdFrame = cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Frame);
						InContext.Expect(SdFrame != nullptr, "SD frame");
						const cocos2d::Size SdSize = SdFrame ? SdFrame->getOriginalSize() : cocos2d::Size::ZERO;

						ApplyHdTextures(true);
						const TextureQualityConfig& Config = GetTextureQualityConfig();
						InContext.ExpectNear(cocos2d::Director::getInstance()->getContentScaleFactor(), Config.ContentScale, 0.001f, "HD: content scale stays fixed");
						InContext.ExpectEqual(GameContext::Get<ResourceManager>().GetAtlasLoadedPath(Atlas), MapAtlasPath(AtlasFile, true, Config), "HD atlas loaded");
						cocos2d::SpriteFrame* HdFrame = cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Frame);
						InContext.Expect(HdFrame != nullptr, "HD frame");
						if (HdFrame)
						{
							InContext.ExpectNear(HdFrame->getOriginalSize().width, SdSize.width, 0.5f, "same width in points");
							InContext.ExpectNear(HdFrame->getOriginalSize().height, SdSize.height, 0.5f, "same height in points");
							InContext.ExpectNear(HdFrame->getOriginalSizeInPixels().width, SdSize.width * Config.HdScale, 0.5f, "more pixels");
						}
						ApplyHdTextures(bWasHd); });

	InSuite.Add("Display: art styles come from the config: pixel art is SD and sharp, 3D look tilts and casts shadows", [](TestContext& InContext)
		{
						const ArtStyleDef& Pixel = GetArtStyleDef(static_cast<int>(EArtStyle::PixelArt));
						const ArtStyleDef& Classic = GetArtStyleDef(static_cast<int>(EArtStyle::Classic));
						const ArtStyleDef& Look3D = GetArtStyleDef(static_cast<int>(EArtStyle::Look3D));
						InContext.Expect(Pixel.Textures == ETextureQuality::Sd && !Pixel.bSmooth && !Pixel.bWallMerge && !Pixel.bTilt && !Pixel.bShadows, "pixel art");
						InContext.Expect(Classic.Textures == ETextureQuality::Hd && Classic.bSmooth && !Classic.bTilt && !Classic.bWallSides, "classic");
						InContext.Expect(Look3D.Textures == ETextureQuality::Hd && Look3D.bWallMerge && Look3D.bTilt && Look3D.bShadows && Look3D.bWallSides, "3D look");
						InContext.Expect(&GetArtStyleDef(99) == &Look3D && &GetArtStyleDef(-1) == &Pixel, "out of range values are clamped"); });

	InSuite.Add("Display: SD textures are enlarged to the content scale with the same size in points", [](TestContext& InContext)
		{
						const ETextureQuality WasQuality = GetTextureQuality();
						const std::string Frame = "player_tank";
						ApplyTextureQuality(ETextureQuality::Hd);
						cocos2d::SpriteFrame* HdFrame = cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Frame);
						const cocos2d::Size HdSize = HdFrame ? HdFrame->getOriginalSize() : cocos2d::Size::ZERO;
						ApplyTextureQuality(ETextureQuality::Sd);
						const TextureQualityConfig& Config = GetTextureQualityConfig();
						InContext.ExpectNear(cocos2d::Director::getInstance()->getContentScaleFactor(), Config.ContentScale, 0.001f, "content scale stays fixed");
						cocos2d::SpriteFrame* SdFrame = cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Frame);
						InContext.Expect(SdFrame != nullptr, "SD frame");
						if (SdFrame)
						{
							InContext.ExpectNear(SdFrame->getOriginalSize().width, HdSize.width, 0.5f, "same width in points");
							InContext.ExpectNear(SdFrame->getOriginalSizeInPixels().width, HdSize.width * Config.ContentScale, 0.5f, "pixels match the content scale");
						}
						ApplyTextureQuality(WasQuality); });

	InSuite.Add("Display: switching SD, HD and SD keeps label font atlases valid", [](TestContext& InContext)
		{
						const bool bWasHd = IsHdTextures();
						ApplyHdTextures(false);
						constexpr float DesignFontSize = 24.0f;
						cocos2d::TTFConfig FontConfig(PathOf(ids::fonts::Plain, model::ResourceKind::Font).c_str(), DesignFontSize * view::cocos::widgets::GetUiScale());
						cocos2d::Label* MenuLabel = view::cocos::widgets::CreateLabel("Continue", DesignFontSize, cocos2d::Color3B::WHITE, false);
						cocos2d::Director::getInstance()->getRunningScene()->addChild(MenuLabel);
						const cocos2d::Size SdSize = MenuLabel->getContentSize();
						float SdLineHeight = 0.0f;

						const auto CheckAtlas = [&](const std::string_view InStep)
							{
								const float Scale = cocos2d::Director::getInstance()->getContentScaleFactor();
								// The cache lends the atlas without a reference: releasing it here would free it under the label.
								cocos2d::FontAtlas* Atlas = cocos2d::FontAtlasCache::getFontAtlasTTF(&FontConfig);
								InContext.Expect(Atlas != nullptr, std::string(InStep) + ": atlas exists");
								InContext.Expect(MenuLabel->getFontAtlas() == Atlas, std::string(InStep) + ": the label uses the cached atlas");
								if (Atlas)
								{
									const float LineHeightInPoints = Atlas->getLineHeight() / Scale;
									if (SdLineHeight == 0.0f)
									{
										SdLineHeight = LineHeightInPoints;
									}
									InContext.ExpectNear(LineHeightInPoints, SdLineHeight, 1.5f, std::string(InStep) + ": glyphs rasterized at the content scale");
								}
								MenuLabel->setString("Continue!");
								MenuLabel->setString("Continue");
								MenuLabel->updateContent();
								InContext.Expect(Atlas != nullptr && Atlas->getTexture(0) != nullptr, std::string(InStep) + ": atlas has a texture");
								InContext.ExpectNear(MenuLabel->getContentSize().width, SdSize.width, 2.0f, std::string(InStep) + ": label keeps its width");
								InContext.ExpectNear(MenuLabel->getContentSize().height, SdSize.height, 2.0f, std::string(InStep) + ": label keeps its height");
							};

						CheckAtlas("SD");
						ApplyHdTextures(true);
						CheckAtlas("HD");
						ApplyHdTextures(false);
						CheckAtlas("SD again");
						MenuLabel->removeFromParent();
						ApplyHdTextures(bWasHd); });

	InSuite.Add("Display: smoothing, vertical sync and the volume apply at once", [](TestContext& InContext)
		{
						GameContext::Get<ResourceManager>().SetSmoothPixels(true);
						InContext.Expect(GameContext::Get<ResourceManager>().IsSmoothPixels(), "smooth pixels");
						GameContext::Get<ResourceManager>().SetSmoothPixels(false);
						InContext.Expect(!GameContext::Get<ResourceManager>().IsSmoothPixels(), "sharp pixels again");

						const bool bVsync = IsVerticalSyncEnabled();
						SetVerticalSyncEnabled(true);
						InContext.Expect(GetVerticalSyncInterval() != 0, "the driver has vertical sync on");
						SetVerticalSyncEnabled(false);
						InContext.Expect(GetVerticalSyncInterval() <= 0, "and off");
						SetVerticalSyncEnabled(bVsync);

						const float CurrentVolume = GameContext::Get<AudioManager>().GetVolume();
						GameContext::Get<AudioManager>().SetVolume(0.4f);
						InContext.ExpectNear(GameContext::Get<AudioManager>().GetVolume(), 0.4f, 0.001f, "the effects volume");
						GameContext::Get<AudioManager>().SetVolume(CurrentVolume); });

	InSuite.Add("Display: a level's frame rate limit is applied, menus run at 60", [](TestContext& InContext)
		{
						auto DirectorInstance = cocos2d::Director::getInstance();
						ApplyFpsLimit(30);
						InContext.ExpectNear(static_cast<float>(DirectorInstance->getAnimationInterval()), 1.0f / 30.0f, 0.0001f, "30 FPS");
						ApplyFpsLimit(0);
						InContext.Expect(DirectorInstance->getAnimationInterval() < 1.0 / 500.0, "unlimited");
						ApplyMenuFrameRate();
						InContext.ExpectNear(static_cast<float>(DirectorInstance->getAnimationInterval()), 1.0f / MenuFps, 0.0001f, "the menu rate"); });
}
} // namespace game::tests
