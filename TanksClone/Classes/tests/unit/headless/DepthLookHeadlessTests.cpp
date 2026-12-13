#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/DepthLookHeadlessTests.h"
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
#include "game/level/EnemyCatalog.h"
#include "game/level/EnemyCatalogLoader.h"
#include "game/level/LevelDataLoader.h"
#include "game/ResourceManifest.h"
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
#include "platform/cocos/LegacyProfile.h"
#include "platform/SplashWindow.h"
#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "services/ProfileSerializer.h"
#include "model/editor/EditorLayout.h"
#include "model/editor/EditorPalette.h"
#include "model/tilemerge/GroundMap.h"
#include "model/tilemerge/TileMergeSettings.h"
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
#include "platform/DisplaySettings.h"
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
void AddDepthLookHeadlessTests(TestSuite& InSuite)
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
						const model::Vec2f Screen{ Tilted.ProjectGround(model::Vec2f(1.0f, 1.0f)) };
						InContext.Expect(std::abs(Screen.X - 1.0f) < 0.001f && std::abs(Screen.Y - 0.866f) < 0.001f, "a ground offset is squashed only vertically");
						InContext.ExpectNear(model::ViewCamera(5.0f).GetPitchDeg(), model::ViewCamera::MinPitchDeg, 0.001f, "the pitch is clamped"); });

	InSuite.Add("Depth look: shadows fall away from the light, longer for taller casters and a lower light", [](TestContext& InContext)
		{
						model::SceneLight Light;
						Light.SetAzimuthDeg(90.0f);
						Light.SetElevationDeg(45.0f);
						const model::Vec2f Shadow{ Light.GetShadowOffset(1.0f) };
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
						bool bOldGone{ true };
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


	InSuite.Add("Depth look: settings read the camera, light, heights, quality and a level light", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(R"({
				"camera": { "pitch_deg": 60 },
				"light": { "azimuth_deg": 90, "elevation_deg": 45, "shadow_opacity": 0.4, "ambient": [200, 210, 255] },
				"heights": { "walls": { "brick": 1.0, "water": 0.0 }, "hull": 0.3, "turret": 0.2 },
				"quality": { "low": { "shadow_layer_scale": 0.5, "light_shader": false }, "ultra": { "light_shader": true, "features": { "normal_map": true, "highlight": false } } },
				"lit_classes": { "floor": { "highlight": false, "bump": true, "normal_map": false } }
			})", "test") };
						model::DepthLookSettings Settings;
						Settings.Load(*Root);
						Settings.ApplyQuality(*Root, model::GraphicsQuality::Ultra);
						InContext.ExpectNear(Settings.GetCamera().GetPitchDeg(), 60.0f, 0.001f, "pitch");
						InContext.ExpectNear(Settings.GetLight().GetShadowOpacity(), 0.4f, 0.001f, "shadow opacity");
						InContext.Expect(Settings.GetLight().GetAmbient() == model::Color(200, 210, 255), "ambient color");
						InContext.ExpectNear(Settings.GetHeights().GetWall(model::EMergeMaterial::Brick), 1.0f, 0.001f, "brick height");
						InContext.ExpectNear(Settings.GetHeights().GetWall(model::EMergeMaterial::Stone), 0.8f, 0.001f, "an unlisted wall keeps its default");
						InContext.ExpectNear(Settings.GetHeights().GetCaster(model::EDepthCaster::Hull), 0.3f, 0.001f, "hull height");
						InContext.Expect(Settings.IsLightShaderEnabled() && Settings.GetFeatures(model::LitClass::Tank).bNormalMap && !Settings.GetFeatures(model::LitClass::Tank).bHighlight, "ultra turns the light shader and normal maps on and the highlight off");
						InContext.Expect(!Settings.GetFeatures(model::LitClass::Floor).bNormalMap, "a class profile can switch a term off for that class only");
						InContext.ExpectNear(Settings.GetScreenShadow(1.0f).Y, -0.866f, 0.001f, "the screen shadow is the ground shadow seen through the camera");
						const auto Night{ JsonConfigNode::Parse(R"({ "azimuth_deg": 270, "elevation_deg": 20 })", "test") };
						Settings.ApplyLevelLight(*Night);
						InContext.Expect(Settings.GetScreenShadow(1.0f).Y > 1.0f, "a low level light from below throws long shadows up");
						InContext.ExpectNear(Settings.GetLight().GetShadowOpacity(), 0.4f, 0.001f, "the level light keeps what it does not set"); });


	InSuite.Add("Light features: per-class scales multiply, and a switched-off term gives zero", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(R"({ "bump": true, "highlight": false, "bump_scale": 0.5, "highlight_scale": 2.0 })", "test") };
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
						std::string File{ R"({ "a": 1, "lit_classes": { "tank": { "bump": false } }, "b": 2 })" };
						InContext.Expect(model::LitClassesWriter::Replace(File, model::LitClassesWriter::Format(Classes)), "the block is found");
						const auto Root{ JsonConfigNode::Parse(File, "test") };
						InContext.Expect(Root && Root->FindChild("a") && Root->FindChild("b"), "the rest of the file stays");
						model::LightFeatures Floor;
						Floor.Load(*Root->FindChild("lit_classes")->FindChild("floor"));
						InContext.Expect(!Floor.bHighlight, "floor highlight written off");
						InContext.ExpectNear(Floor.BumpScale, 0.5f, 0.001f, "scale kept");
						std::string Missing{ "{}" };
						InContext.Expect(!model::LitClassesWriter::Replace(Missing, "x"), "no block, no change"); });


	InSuite.Add("Depth look: turning bump mapping off in the menu removes bump and normals from every class", [](TestContext& InContext)
		{
						model::DepthLookSettings Settings;
						Settings.SetBumpMapping(true);
						InContext.Expect(Settings.GetFeatures(model::LitClass::Wall).bBump, "on by default");
						Settings.SetBumpMapping(false);
						const model::LightFeatures Wall{ Settings.GetFeatures(model::LitClass::Wall) };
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
						const auto Root{ JsonConfigNode::Parse(R"({
				"light": { "ambient": [200, 200, 255] },
				"grade": { "default": [255, 255, 255], "tilesets": { "snow": [200, 220, 255], "desert": [255, 236, 200] } }
			})", "test") };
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
						Walls.SetWallView(model::EWallViewMode::Raised);
						Depth.ApplyToWalls(Walls);
						const float Height{ Depth.GetHeights().GetWall(model::EMergeMaterial::Brick) };
						const float Pixels{ model::TileMergeSettings::TexturePixelsPerTile };
						InContext.ExpectNear(Walls.GetShadowOffsetPx(), -Height * Pixels, 0.01f, "light from the right: the wall shadow falls left");
						InContext.ExpectNear(Walls.GetShadowLengthPx(), 0.0f, 0.01f, "light from the right: no vertical reach");
						InContext.ExpectNear(Walls.GetSideFacePx(), Depth.GetCamera().GetSideHeight(Height) * Pixels, 0.01f, "the side face is the wall height seen by the camera");
						InContext.ExpectNear(Walls.GetRisePx(), Walls.GetSideFacePx() + (Walls.GetTopSquash() - 1.0f) * Pixels, 0.01f, "a wall rises by what its front and shortened top need beyond the tile");
						model::TileMergeSettings Level;
						Depth.ApplyToWalls(Level);
						InContext.Expect(Level.IsSideView() && Level.GetRisePx() == 0.0f, "walls kept in their tiles still show a front");
						InContext.Expect(std::abs(Walls.GetEdgeLightDirX() - 1.0f) < 0.001f && std::abs(Walls.GetEdgeLightDirY()) < 0.001f, "light from the right: the right wall edges are lit");
						Depth.GetLight().SetAzimuthDeg(270.0f);
						Depth.ApplyToWalls(Walls);
						InContext.ExpectNear(Walls.GetShadowLengthPx(), -Height * Depth.GetCamera().GetSquash() * Pixels, 0.01f, "light from below: the shadow falls up, squashed by the camera");
						InContext.ExpectNear(Walls.GetEdgeLightDirY(), 1.0f, 0.001f, "light from below: the lower wall edges are lit (map y grows down)");
						model::TileMergeSettings Flat;
						Flat.SetWallView(model::EWallViewMode::TopDown);
						Depth.ApplyToWalls(Flat);
						InContext.Expect(!Flat.IsSideView(), "the straight-down view has no side faces, whatever the camera"); });


	InSuite.Add("Depth look: the game config loads and every change bumps the manager's revision", [](TestContext& InContext)
		{
						DepthLook& Look{ GameContext::Get<DepthLook>() };
						Look.Reload(model::GraphicsQuality::Middle);
						const std::uint32_t Before{ Look.GetRevision() };
						const model::DepthLookSettings& Settings{ Look.GetSettings() };
						InContext.ExpectNear(Settings.GetCamera().GetSquash(), 0.78f, 0.005f, "the default camera keeps today's tank squash");
						const model::Vec2f WallShadow{ Settings.GetScreenShadow(Settings.GetHeights().GetWall(model::EMergeMaterial::Brick)) * 64.0f };
						InContext.Expect(std::abs(WallShadow.X - 14.0f) < 1.0f && std::abs(WallShadow.Y + 28.0f) < 1.0f, "the default light keeps today's wall shadow (14 px right, 28 px down per 64 px tile)");
						InContext.ExpectNear(Settings.GetCamera().GetSideHeight(Settings.GetHeights().GetWall(model::EMergeMaterial::Brick)) * 64.0f, 32.0f, 1.0f, "the default wall side stays 32 px");
						Look.EditSettings().GetLight().SetAzimuthDeg(0.0f);
						InContext.Expect(Look.GetRevision() != Before, "an edit bumps the revision");
						Look.Reload(model::GraphicsQuality::Middle);
						InContext.ExpectNear(Look.GetSettings().GetLight().GetAzimuthDeg(), 111.3f, 0.01f, "reload restores the config light"); });
}
} // namespace game::tests
