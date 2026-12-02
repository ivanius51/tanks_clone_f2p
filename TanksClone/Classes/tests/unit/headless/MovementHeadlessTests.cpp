#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/MovementHeadlessTests.h"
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
#include "game/EnemyCatalog.h"
#include "game/EnemyCatalogLoader.h"
#include "game/LevelDataLoader.h"
#include "game/ResourceManifest.h"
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
#include "services/DisplaySettings.h"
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
void AddMovementHeadlessTests(TestSuite& InSuite)
{
	

	InSuite.Add("Weapons: the auto-fire upgrade reaches the tank from the shop", [](TestContext& InContext)
		{
						const auto& Upgrades = GameContext::Get<UpgradeManager>().GetUpgrades();
						const bool bHasCannonUpgrade = std::any_of(Upgrades.begin(), Upgrades.end(), [](const UpgradeDef& InUpgrade)
							{
								return InUpgrade.Id == "auto_fire_cannon" && InUpgrade.AutoFireWeapon == "cannon" && InUpgrade.MaxLevel == 1;
							});
						InContext.Expect(bHasCannonUpgrade, "auto_fire_cannon is a one-level upgrade for the cannon"); });

	

	

	

	

	

	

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

	

	

	InSuite.Add("Display: art styles come from the config: pixel art is SD and sharp, 3D look tilts and casts shadows", [](TestContext& InContext)
		{
						const ArtStyleDef& Pixel = GetArtStyleDef(static_cast<int>(EArtStyle::PixelArt));
						const ArtStyleDef& Classic = GetArtStyleDef(static_cast<int>(EArtStyle::Classic));
						const ArtStyleDef& Look3D = GetArtStyleDef(static_cast<int>(EArtStyle::Look3D));
						InContext.Expect(Pixel.Textures == ETextureQuality::Sd && !Pixel.bSmooth && !Pixel.bWallMerge && !Pixel.bTilt && !Pixel.bShadows, "pixel art");
						InContext.Expect(Classic.Textures == ETextureQuality::Hd && Classic.bSmooth && !Classic.bTilt && !Classic.bWallSides, "classic");
						InContext.Expect(Look3D.Textures == ETextureQuality::Hd && Look3D.bWallMerge && Look3D.bTilt && Look3D.bShadows && Look3D.bWallSides, "3D look");
						InContext.Expect(&GetArtStyleDef(99) == &Look3D && &GetArtStyleDef(-1) == &Pixel, "out of range values are clamped"); });

	

	

	

	
}
} // namespace game::tests
