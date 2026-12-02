#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/DepthLookTests.h"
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
void AddDepthLookTests(TestSuite& InSuite)
{
	InSuite.Add("Depth look: the camera squash, side height and lift come from one pitch", [](TestContext& InContext)
		{
						const model::ViewCamera TopDown(90.0f);
						InContext.ExpectNear(TopDown.GetSquash(), 1.0f, 0.001f, "straight down: no squash");
						InContext.ExpectNear(TopDown.GetSideHeight(1.0f), 0.0f, 0.001f, "straight down: no visible sides");
						const model::ViewCamera Tilted(60.0f);
						InContext.ExpectNear(Tilted.GetSquash(), 0.866f, 0.001f, "squash is sin(pitch)");
						InContext.ExpectNear(Tilted.GetSideHeight(2.0f), 1.0f, 0.001f, "side is height * cos(pitch)");
						InContext.ExpectNear(Tilted.GetLift(2.0f), Tilted.GetSideHeight(2.0f), 0.001f, "a raised part lifts by its side height");
						const model::Vec2f Screen = Tilted.ProjectGround(model::Vec2f(1.0f, 1.0f));
						InContext.Expect(std::abs(Screen.X - 1.0f) < 0.001f && std::abs(Screen.Y - 0.866f) < 0.001f, "a ground offset is squashed only vertically");
						InContext.ExpectNear(model::ViewCamera(5.0f).GetPitchDeg(), model::ViewCamera::MinPitchDeg, 0.001f, "the pitch is clamped"); });

	InSuite.Add("Depth look: shadows fall away from the light, longer for taller casters and a lower light", [](TestContext& InContext)
		{
						model::SceneLight Light;
						Light.SetAzimuthDeg(90.0f);
						Light.SetElevationDeg(45.0f);
						const model::Vec2f Shadow = Light.GetShadowOffset(1.0f);
						InContext.Expect(std::abs(Shadow.X) < 0.001f && std::abs(Shadow.Y + 1.0f) < 0.001f, "light from above on screen: the shadow falls down, as long as the height at 45 degrees");
						InContext.ExpectNear(Light.GetShadowOffset(2.0f).Y, -2.0f, 0.001f, "twice as tall, twice as long");
						InContext.ExpectNear(Light.GetShadowOffset(0.0f).Y, 0.0f, 0.001f, "no height, no shadow");
						Light.SetAzimuthDeg(180.0f);
						InContext.ExpectNear(Light.GetShadowOffset(1.0f).X, 1.0f, 0.001f, "light from the left: the shadow falls right");
						Light.SetElevationDeg(90.0f);
						InContext.ExpectNear(Light.GetShadowOffset(1.0f).X, 0.0f, 0.001f, "light straight above: the shadow stays under");
						Light.SetAzimuthDeg(-90.0f);
						InContext.ExpectNear(Light.GetAzimuthDeg(), 270.0f, 0.001f, "the azimuth wraps into 0..360"); });

	InSuite.Add("Depth look: an edge facing the light is lit, the opposite edge darkened", [](TestContext& InContext)
		{
						model::SceneLight Light;
						Light.SetAzimuthDeg(0.0f);
						InContext.ExpectNear(Light.GetEdgeShade(model::Vec2f(1.0f, 0.0f), 0.3f), 1.3f, 0.001f, "facing the light");
						InContext.ExpectNear(Light.GetEdgeShade(model::Vec2f(-1.0f, 0.0f), 0.3f), 0.7f, 0.001f, "facing away");
						InContext.ExpectNear(Light.GetEdgeShade(model::Vec2f(0.0f, 1.0f), 0.3f), 1.0f, 0.001f, "side-on: unchanged"); });

	InSuite.Add("Depth look: light flashes fade over their life and the weakest gives way when all slots are taken", [](TestContext& InContext)
		{
						model::PointLightDef Def;
						Def.RadiusTiles = 2.0f;
						Def.Intensity = 1.0f;
						Def.Life = 1.0f;
						model::PointLights Flashes;
						Flashes.Spawn(Def, { 10.0f, 20.0f }, 128.0f);
						InContext.ExpectEqual(Flashes.GetCount(), 1, "a flash is spawned");
						Flashes.Tick(0.5f);
						InContext.ExpectNear(Flashes.GetStrength(0), 0.5f, 0.001f, "half its life: half as strong");
						for (int Index = 0; Index < model::PointLights::MaxLights; ++Index)
						{
							Flashes.Spawn(Def, { static_cast<float>(Index), 0.0f }, 128.0f);
						}
						InContext.ExpectEqual(Flashes.GetCount(), model::PointLights::MaxLights, "never more than the slots");
						bool bOldGone = true;
						for (int Index = 0; Index < Flashes.GetCount(); ++Index)
						{
							bOldGone = bOldGone && Flashes.Get(Index).Position.Y == 0.0f;
						}
						InContext.Expect(bOldGone, "the faded flash gave its slot to a new one");
						Flashes.Tick(1.0f);
						InContext.ExpectEqual(Flashes.GetCount(), 0, "flashes are gone after their life");
						Def.Life = 0.0f;
						Flashes.Spawn(Def, { 0.0f, 0.0f }, 128.0f);
						InContext.ExpectEqual(Flashes.GetCount(), 0, "a flash without a life is not spawned"); });

	InSuite.Add("Depth look: the sprite light follows the sprite's turn into its texture, in shared direction steps", [](TestContext& InContext)
		{
						model::SceneLight Light;
						Light.SetAzimuthDeg(90.0f);
						const model::Vec2f Upright = Light.GetTextureDirection(0.0f);
						InContext.Expect(std::abs(Upright.X) < 0.001f && std::abs(Upright.Y + 1.0f) < 0.001f, "light from the top of the screen: toward the texture's top row");
						const model::Vec2f Turned = Light.GetTextureDirection(90.0f);
						InContext.Expect(std::abs(Turned.X + 1.0f) < 0.001f && std::abs(Turned.Y) < 0.001f, "turned a quarter clockwise: the sprite's left side faces the light");
						InContext.ExpectEqual(SpriteLight::GetDirectionBucket(0.0f), 0, "upright");
						InContext.ExpectEqual(SpriteLight::GetDirectionBucket(360.0f / SpriteLight::DirectionBuckets), 1, "one step");
						InContext.ExpectEqual(SpriteLight::GetDirectionBucket(360.0f), 0, "a full turn wraps");
						InContext.ExpectEqual(SpriteLight::GetDirectionBucket(-360.0f / SpriteLight::DirectionBuckets), SpriteLight::DirectionBuckets - 1, "negative turns wrap"); });

	InSuite.Add("Depth look: settings read the camera, light, heights, quality and a level light", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({
				"camera": { "pitch_deg": 60 },
				"light": { "azimuth_deg": 90, "elevation_deg": 45, "shadow_opacity": 0.4, "ambient": [200, 210, 255] },
				"heights": { "walls": { "brick": 1.0, "water": 0.0 }, "hull": 0.3, "turret": 0.2 },
				"quality": { "low": { "shadow_layer_scale": 0.5, "light_shader": false }, "ultra": { "light_shader": true, "features": { "normal_map": true, "highlight": false } } },
				"lit_classes": { "floor": { "highlight": false, "bump": true, "normal_map": false } }
			})", "test");
						model::DepthLookSettings Settings;
						Settings.Load(*Root);
						Settings.ApplyQuality(*Root, model::GraphicsQuality::Ultra);
						InContext.ExpectNear(Settings.GetCamera().GetPitchDeg(), 60.0f, 0.001f, "pitch");
						InContext.ExpectNear(Settings.GetLight().GetShadowOpacity(), 0.4f, 0.001f, "shadow opacity");
						InContext.Expect(Settings.GetLight().GetAmbient() == model::Color(200, 210, 255), "ambient color");
						InContext.ExpectNear(Settings.GetHeights().GetWall(model::MergeMaterial::Brick), 1.0f, 0.001f, "brick height");
						InContext.ExpectNear(Settings.GetHeights().GetWall(model::MergeMaterial::Stone), 0.8f, 0.001f, "an unlisted wall keeps its default");
						InContext.ExpectNear(Settings.GetHeights().GetCaster(model::DepthCaster::Hull), 0.3f, 0.001f, "hull height");
						InContext.Expect(Settings.IsLightShaderEnabled() && Settings.GetFeatures(model::LitClass::Tank).bNormalMap && !Settings.GetFeatures(model::LitClass::Tank).bHighlight, "ultra turns the light shader and normal maps on and the highlight off");
						InContext.Expect(!Settings.GetFeatures(model::LitClass::Floor).bNormalMap, "a class profile can switch a term off for that class only");
						InContext.ExpectNear(Settings.GetScreenShadow(1.0f).Y, -0.866f, 0.001f, "the screen shadow is the ground shadow seen through the camera");
						const auto Night = JsonConfigNode::Parse(R"({ "azimuth_deg": 270, "elevation_deg": 20 })", "test");
						Settings.ApplyLevelLight(*Night);
						InContext.Expect(Settings.GetScreenShadow(1.0f).Y > 1.0f, "a low level light from below throws long shadows up");
						InContext.ExpectNear(Settings.GetLight().GetShadowOpacity(), 0.4f, 0.001f, "the level light keeps what it does not set"); });

	InSuite.Add("Scene light: the debug sliders keep every value in range", [](TestContext& InContext)
		{
						model::SceneLight Light;
						Light.SetShadowOpacity(3.0f);
						Light.SetHighlightStrength(-1.0f);
						Light.SetRimPx(100.0f);
						Light.SetEdgeDark(2.0f);
						Light.SetBumpStrength(100.0f);
						InContext.ExpectNear(Light.GetShadowOpacity(), 1.0f, 0.001f, "shadow opacity tops at 1");
						InContext.ExpectNear(Light.GetHighlightStrength(), 0.0f, 0.001f, "highlight bottoms at 0");
						InContext.Expect(Light.GetRimPx() <= 8.0f && Light.GetBumpStrength() <= 8.0f, "rim and bump stay capped");
						InContext.ExpectNear(Light.GetEdgeDark(), 1.0f, 0.001f, "edge dark tops at 1"); });

	InSuite.Add("Light features: per-class scales multiply, and a switched-off term gives zero", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({ "bump": true, "highlight": false, "bump_scale": 0.5, "highlight_scale": 2.0 })", "test");
						model::LightFeatures Class;
						Class.Load(*Root);
						InContext.ExpectNear(Class.Bump(2.0f), 1.0f, 0.001f, "bump scaled by half");
						InContext.ExpectNear(Class.Highlight(1.0f), 0.0f, 0.001f, "highlight off gives zero whatever its scale");
						model::LightFeatures Quality;
						Quality.BumpScale = 0.5f;
						InContext.ExpectNear((Class & Quality).BumpScale, 0.25f, 0.001f, "scales multiply when profiles combine"); });

	InSuite.Add("Lit classes writer: the block is rewritten in place and loads back", [](TestContext& InContext)
		{
						std::array<model::LightFeatures, model::LitClassCount> Classes;
						Classes[2].bHighlight = false;
						Classes[2].BumpScale = 0.5f;
						std::string File = R"({ "a": 1, "lit_classes": { "tank": { "bump": false } }, "b": 2 })";
						InContext.Expect(model::LitClassesWriter::Replace(File, model::LitClassesWriter::Format(Classes)), "the block is found");
						const auto Root = JsonConfigNode::Parse(File, "test");
						InContext.Expect(Root && Root->FindChild("a") && Root->FindChild("b"), "the rest of the file stays");
						model::LightFeatures Floor;
						Floor.Load(*Root->FindChild("lit_classes")->FindChild("floor"));
						InContext.Expect(!Floor.bHighlight, "floor highlight written off");
						InContext.ExpectNear(Floor.BumpScale, 0.5f, 0.001f, "scale kept");
						std::string Missing = "{}";
						InContext.Expect(!model::LitClassesWriter::Replace(Missing, "x"), "no block, no change"); });

	InSuite.Add("Light editor: the map has the object in the middle and a player and a spawner", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({ "spawns": [ { "caption": "Tank", "object": "P" }, { "caption": "Wall", "object": "#" }, { "caption": "Road", "ground": "=" } ] })", "test");
						model::LightEditorSpawns Spawns;
						Spawns.Load(*Root);
						InContext.Expect(Spawns.GetCount() == 3, "three spawns");
						const model::LightEditorMap Wall = Spawns.BuildMap(1);
						InContext.Expect(Wall.Rows.Size() == 3 && Wall.Rows[1] == ".#." && Wall.Rows[2] == "P.." && Wall.Rows[0] == "..E", "wall in the middle, player and spawner in corners");
						InContext.Expect(Wall.Ground.IsEmpty(), "a wall has no ground rows");
						const model::LightEditorMap Tank = Spawns.BuildMap(0);
						InContext.Expect(Tank.Rows[1] == ".P." && Tank.Rows[2] == "...", "the tank is the player in the middle");
						const model::LightEditorMap Road = Spawns.BuildMap(2);
						InContext.Expect(Road.Ground.Size() == 3 && Road.Ground[1] == "===", "a floor fills the ground rows"); });

	InSuite.Add("Depth look: turning bump mapping off in the menu removes bump and normals from every class", [](TestContext& InContext)
		{
						model::DepthLookSettings Settings;
						Settings.SetBumpMapping(true);
						InContext.Expect(Settings.GetFeatures(model::LitClass::Wall).bBump, "on by default");
						Settings.SetBumpMapping(false);
						const model::LightFeatures Wall = Settings.GetFeatures(model::LitClass::Wall);
						InContext.Expect(!Wall.bBump && !Wall.bNormalMap && !Settings.GetFeatures(model::LitClass::Floor).bTileNormals, "no bump, normal map or tile normals"); });

	InSuite.Add("Depth look: copied tuning keeps the editor's light and class scales", [](TestContext& InContext)
		{
						model::DepthLookSettings Edited;
						Edited.GetLight().SetBumpStrength(3.0f);
						Edited.EditClassFeatures(model::LitClass::Wall).BumpScale = 0.25f;
						model::DepthLookSettings Fresh;
						Fresh.CopyTuning(Edited);
						InContext.ExpectNear(Fresh.GetLight().GetBumpStrength(), 3.0f, 0.001f, "light copied");
						InContext.ExpectNear(Fresh.GetClassFeatures(model::LitClass::Wall).BumpScale, 0.25f, 0.001f, "class scale copied"); });

	InSuite.Add("Light controls: rows grey out when the class or quality switches their term off", [](TestContext& InContext)
		{
						model::LightFeatures Features;
						Features.bHighlight = false;
						InContext.Expect(!model::IsLightControlActive(Features, model::LitClass::Floor, model::LightControl::Highlight), "highlight row off");
						InContext.Expect(!model::IsLightControlActive(Features, model::LitClass::Floor, model::LightControl::RimPx), "rim follows highlight");
						InContext.Expect(model::IsLightControlActive(Features, model::LitClass::Floor, model::LightControl::TileNormals), "tile normals on the floor with bump");
						InContext.Expect(!model::IsLightControlActive(Features, model::LitClass::Tank, model::LightControl::TileNormals), "tile normals only for the floor");
						Features.bBump = false;
						InContext.Expect(!model::IsLightControlActive(Features, model::LitClass::Floor, model::LightControl::TileNormals), "tile normals need bump"); });

	InSuite.Add("Depth look: the world grade is the scene ambient times the tileset's color", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({
				"light": { "ambient": [200, 200, 255] },
				"grade": { "default": [255, 255, 255], "tilesets": { "snow": [200, 220, 255], "desert": [255, 236, 200] } }
			})", "test");
						model::DepthLookSettings Settings;
						Settings.Load(*Root);
						InContext.Expect(Settings.GetWorldGrade() == model::Color(200, 200, 255), "no tileset: the scene ambient alone");
						Settings.SetTileset("snow");
						InContext.Expect(Settings.GetWorldGrade() == model::Color(156, 172, 255), "snow multiplies the ambient channel by channel");
						Settings.SetTileset("unknown");
						InContext.Expect(Settings.GetWorldGrade() == model::Color(200, 200, 255), "an unlisted tileset takes the default grade");
						InContext.Expect(model::WorldGrade::IsNeutral(model::Color(255, 255, 255)) && !model::WorldGrade::IsNeutral(model::Color(255, 254, 255)), "neutral means every channel at full"); });

	InSuite.Add("Depth look: wall shadows and side faces follow the light and the camera, in any direction", [](TestContext& InContext)
		{
						model::DepthLookSettings Depth;
						Depth.GetCamera().SetPitchDeg(60.0f);
						Depth.GetLight().SetElevationDeg(45.0f);
						Depth.GetLight().SetAzimuthDeg(0.0f);
						model::TileMergeSettings Walls;
						Walls.SetSideFacePx(1.0f);
						Depth.ApplyToWalls(Walls);
						const float Height = Depth.GetHeights().GetWall(model::MergeMaterial::Brick);
						const float Pixels = model::TileMergeSettings::TexturePixelsPerTile;
						InContext.ExpectNear(Walls.GetShadowOffsetPx(), -Height * Pixels, 0.01f, "light from the right: the wall shadow falls left");
						InContext.ExpectNear(Walls.GetShadowLengthPx(), 0.0f, 0.01f, "light from the right: no vertical reach");
						InContext.ExpectNear(Walls.GetSideFacePx(), Depth.GetCamera().GetSideHeight(Height) * Pixels, 0.01f, "the side face is the wall height seen by the camera");
						InContext.Expect(std::abs(Walls.GetEdgeLightDirX() - 1.0f) < 0.001f && std::abs(Walls.GetEdgeLightDirY()) < 0.001f, "light from the right: the right wall edges are lit");
						Depth.GetLight().SetAzimuthDeg(270.0f);
						Depth.ApplyToWalls(Walls);
						InContext.ExpectNear(Walls.GetShadowLengthPx(), -Height * Depth.GetCamera().GetSquash() * Pixels, 0.01f, "light from below: the shadow falls up, squashed by the camera");
						InContext.ExpectNear(Walls.GetEdgeLightDirY(), 1.0f, 0.001f, "light from below: the lower wall edges are lit (map y grows down)");
						model::TileMergeSettings Flat;
						Flat.SetSidesAllowed(false);
						Flat.SetSideFacePx(0.0f);
						Depth.ApplyToWalls(Flat);
						InContext.Expect(!Flat.IsSideView(), "a quality without side faces keeps them off"); });

	InSuite.Add("Depth look: the tank's ground shadow is its silhouette, moved away from the light by the tank height", [](TestContext& InContext)
		{
						int& ArtStyle = GameContext::Get<ProfileManager>().Get().ArtStyle;
						const int SavedStyle = ArtStyle;
						ArtStyle = static_cast<int>(EArtStyle::Look3D);
						Tank* const CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						Advance(0.05f);
						ArtStyle = SavedStyle;
						if (!CurrentTank)
						{
							return;
						}
						const cocos2d::Sprite* const Hull = static_cast<const cocos2d::Sprite*>(CurrentTank->GetVisualNode());
						const cocos2d::Sprite* Shadow = nullptr;
						for (const cocos2d::Node* const Sibling : Hull->getParent()->getChildren())
						{
							if (Sibling != Hull && Sibling->getName() != ShadowLayer::NodeName && Sibling->getLocalZOrder() == view::cocos::GetZOrder(model::RenderLayer::GroundShadow) && static_cast<const cocos2d::Sprite*>(Sibling)->getSpriteFrame() == Hull->getSpriteFrame())
							{
								Shadow = static_cast<const cocos2d::Sprite*>(Sibling);
							}
						}
						InContext.Expect(Shadow != nullptr, "a shadow sprite with the hull's frame lies on the ground layer");
						if (!Shadow)
						{
							return;
						}
						const model::DepthLookSettings& Settings = GameContext::Get<DepthLook>().GetSettings();
						const model::Vec2f Expected = Settings.GetScreenShadow(Settings.GetHeights().GetCaster(model::DepthCaster::Hull) + Settings.GetHeights().GetCaster(model::DepthCaster::Turret)) * TileSize;
						const cocos2d::Vec2 Fall = Shadow->getPosition() - Hull->getPosition();
						InContext.Expect(std::abs(Fall.x - Expected.X) < 0.05f && std::abs(Fall.y - Expected.Y) < 0.05f, "it falls away from the light by the hull and turret height");
						InContext.Expect(Expected.X > 0.0f && Expected.Y < 0.0f, "with the default light it falls down and to the right, like the walls");
						InContext.Expect(Shadow->getChildByName("track_left") != nullptr, "the tracks are part of the silhouette"); });

	InSuite.Add("Depth look: a small caster's ground shadow falls by its height, in any rotation, and further when it rises", [](TestContext& InContext)
		{
						int& ArtStyle = GameContext::Get<ProfileManager>().Get().ArtStyle;
						const int SavedStyle = ArtStyle;
						ArtStyle = static_cast<int>(EArtStyle::Look3D);
						Tank* const CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							ArtStyle = SavedStyle;
							return;
						}
						cocos2d::Sprite* const Hull = static_cast<cocos2d::Sprite*>(CurrentTank->GetVisualNode());
						cocos2d::Sprite* const Caster = cocos2d::Sprite::createWithSpriteFrame(Hull->getSpriteFrame());
						constexpr float GroundScale = 2.0f;
						Caster->setScale(GroundScale);
						Caster->setRotation(90.0f);
						Caster->setPosition(TileSize * 6.5f, TileSize * 6.5f);
						Hull->getParent()->addChild(Caster);
						GroundShadow::Attach(*Caster, model::DepthCaster::Bonus);
						const cocos2d::Sprite* const Shadow = GroundShadow::Find(*Caster);
						const auto FallOf = [Caster, Shadow]()
							{
								const cocos2d::Vec2 Center(Shadow->getContentSize().width * 0.5f, Shadow->getContentSize().height * 0.5f);
								return Caster->getParent()->convertToNodeSpace(Shadow->convertToWorldSpace(Center)) - Caster->getPosition();
							};
						const model::DepthLookSettings& Settings = GameContext::Get<DepthLook>().GetSettings();
						const float Height = Settings.GetHeights().GetCaster(model::DepthCaster::Bonus);
						const ShadowLayer* const Layer = ShadowLayer::GetCurrent();
						InContext.Expect(Shadow != nullptr && (Shadow->isVisible() || (Layer && Layer->IsRegistered(*Shadow))), "the caster gets a ground shadow, drawn by itself or by the shadow layer");
						if (Shadow)
						{
							const model::Vec2f Expected = Settings.GetScreenShadow(Height) * TileSize;
							const cocos2d::Vec2 Fall = FallOf();
							InContext.Expect(std::abs(Fall.x - Expected.X) < 0.05f && std::abs(Fall.y - Expected.Y) < 0.05f, "a turned caster's shadow still falls away from the light");
							Caster->setScale(GroundScale * 1.5f);
							Advance(0.05f);
							const model::Vec2f Higher = Settings.GetScreenShadow(Height + 0.5f) * TileSize;
							const cocos2d::Vec2 Raised = FallOf();
							InContext.Expect(std::abs(Raised.x - Higher.X) < 0.05f && std::abs(Raised.y - Higher.Y) < 0.05f, "drawn half again as large, it is half a tile up and its shadow falls further");
							InContext.ExpectNear(Shadow->getScale() * Caster->getScale(), GroundScale * Settings.GetHeights().GetShadowScale(model::DepthCaster::Bonus), 0.001f, "the shadow keeps its ground size");
							GroundShadow::Attach(*Caster, model::DepthCaster::Wreck);
							Advance(0.05f);
							const cocos2d::Sprite* const Rebased = GroundShadow::Find(*Caster);
							InContext.Expect(Rebased != nullptr && std::abs(Rebased->getScale() - Settings.GetHeights().GetShadowScale(model::DepthCaster::Wreck)) < 0.001f, "attached again after a resize, the new size is the ground size (no false lift), at the caster's shadow scale");
						}
						Caster->removeFromParent();
						ArtStyle = SavedStyle; });

	InSuite.Add("Depth look: moving casters draw their shadows through one shadow layer at full strength, hidden in the main pass", [](TestContext& InContext)
		{
						int& ArtStyle = GameContext::Get<ProfileManager>().Get().ArtStyle;
						const int SavedStyle = ArtStyle;
						ArtStyle = static_cast<int>(EArtStyle::Look3D);
						Tank* const CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						Advance(0.05f);
						ArtStyle = SavedStyle;
						if (!CurrentTank)
						{
							return;
						}
						cocos2d::Sprite* const Hull = static_cast<cocos2d::Sprite*>(CurrentTank->GetVisualNode());
						ShadowLayer* const Layer = ShadowLayer::Find(*Hull->getParent());
						InContext.Expect(Layer != nullptr, "the tank's layer gets one shadow layer");
						if (!Layer)
						{
							return;
						}
						cocos2d::Sprite* const Caster = cocos2d::Sprite::createWithSpriteFrame(Hull->getSpriteFrame());
						Hull->getParent()->addChild(Caster);
						GroundShadow::Attach(*Caster, model::DepthCaster::Bonus);
						cocos2d::Sprite* const Shadow = GroundShadow::Find(*Caster);
						if (ShadowLayer::GetCurrent() == Layer)
						{
							InContext.Expect(Shadow && Layer->IsRegistered(*Shadow), "a small caster's shadow joins the current layer");
							InContext.Expect(Shadow && Shadow->getOpacity() == 255, "it draws at full strength; the layer applies the light's opacity once");
						}
						Layer->Register(*Shadow, *Caster);
						InContext.Expect(!Shadow->isVisible(), "a layered shadow is hidden from the main pass");
						cocos2d::Renderer* const Renderer = cocos2d::Director::getInstance()->getRenderer();
						Layer->visit(Renderer, cocos2d::Mat4::IDENTITY, 0);
						InContext.Expect(!Shadow->isVisible(), "and stays hidden after the layer drew it");
						const ssize_t Before = Layer->GetShadowCount();
						Caster->removeFromParent();
						Layer->visit(Renderer, cocos2d::Mat4::IDENTITY, 0);
						InContext.Expect(Layer->GetShadowCount() == Before - 1, "a removed caster's shadow leaves the layer"); });

	InSuite.Add("Depth look: the game config loads and every change bumps the manager's revision", [](TestContext& InContext)
		{
						DepthLook& Look = GameContext::Get<DepthLook>();
						Look.Reload(model::GraphicsQuality::Middle);
						const std::uint32_t Before = Look.GetRevision();
						const model::DepthLookSettings& Settings = Look.GetSettings();
						InContext.ExpectNear(Settings.GetCamera().GetSquash(), 0.78f, 0.005f, "the default camera keeps today's tank squash");
						const model::Vec2f WallShadow = Settings.GetScreenShadow(Settings.GetHeights().GetWall(model::MergeMaterial::Brick)) * 64.0f;
						InContext.Expect(std::abs(WallShadow.X - 14.0f) < 1.0f && std::abs(WallShadow.Y + 28.0f) < 1.0f, "the default light keeps today's wall shadow (14 px right, 28 px down per 64 px tile)");
						InContext.ExpectNear(Settings.GetCamera().GetSideHeight(Settings.GetHeights().GetWall(model::MergeMaterial::Brick)) * 64.0f, 32.0f, 1.0f, "the default wall side stays 32 px");
						Look.EditSettings().GetLight().SetAzimuthDeg(0.0f);
						InContext.Expect(Look.GetRevision() != Before, "an edit bumps the revision");
						Look.Reload(model::GraphicsQuality::Middle);
						InContext.ExpectNear(Look.GetSettings().GetLight().GetAzimuthDeg(), 111.3f, 0.01f, "reload restores the config light"); });
}
} // namespace game::tests
