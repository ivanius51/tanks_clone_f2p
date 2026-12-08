#include "tests/unit/engine/DepthLookTests.h"
#include "tests/NodeOf.h"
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
#include "services/ArtStyle.h"
#include "services/DepthLook.h"
#include "services/SpriteLight.h"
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
void AddDepthLookTests(TestSuite& InSuite)
{
	

	

	

	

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

	

	

	InSuite.Add("Light editor: the map has the object in the middle and a player and a spawner", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({ "spawns": [ { "caption": "Vehicle", "object": "P" }, { "caption": "Wall", "object": "#" }, { "caption": "Road", "ground": "=" } ] })", "test");
						model::LightEditorSpawns Spawns;
						Spawns.Load(*Root);
						InContext.Expect(Spawns.GetCount() == 3, "three spawns");
						const model::LightEditorMap Wall = Spawns.BuildMap(1);
						InContext.Expect(Wall.Rows.Size() == 3 && Wall.Rows[1] == ".#." && Wall.Rows[2] == "P.." && Wall.Rows[0] == "..E", "wall in the middle, player and spawner in corners");
						InContext.Expect(Wall.Ground.IsEmpty(), "a wall has no ground rows");
						const model::LightEditorMap Vehicle = Spawns.BuildMap(0);
						InContext.Expect(Vehicle.Rows[1] == ".P." && Vehicle.Rows[2] == "...", "the tank is the player in the middle");
						const model::LightEditorMap Road = Spawns.BuildMap(2);
						InContext.Expect(Road.Ground.Size() == 3 && Road.Ground[1] == "===", "a floor fills the ground rows"); });

	

	

	

	

	

	InSuite.Add("Depth look: the tank's ground shadow is its silhouette, moved away from the light by the tank height", [](TestContext& InContext)
		{
						int& ArtStyle = GameContext::Get<ProfileManager>().Get().ArtStyle;
						const int SavedStyle = ArtStyle;
						ArtStyle = static_cast<int>(EArtStyle::Look3D);
						GameContext::Get<SpriteLight>().ClearFlashes();
						Vehicle* const CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						Advance(0.05f);
						ArtStyle = SavedStyle;
						if (!CurrentTank)
						{
							return;
						}
						const cocos2d::Sprite* const Hull = static_cast<const cocos2d::Sprite*>(tests::NodeOf(*CurrentTank));
						const cocos2d::Sprite* Shadow = nullptr;
						for (const cocos2d::Node* const Sibling : Hull->getParent()->getChildren())
						{
							if (Sibling != Hull && Sibling->getName() != view::cocos::ShadowLayer::NodeName && Sibling->getLocalZOrder() == view::cocos::GetZOrder(model::RenderLayer::GroundShadow) && static_cast<const cocos2d::Sprite*>(Sibling)->getSpriteFrame() == Hull->getSpriteFrame())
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
						// The silhouette is swept from the tank to where the shadow ends: the last copy lies there.
						const model::Vec2f Expected = Settings.GetSpriteShadow(Settings.GetHeights().GetCaster(model::DepthCaster::Hull)) * TileSize;
						const cocos2d::Node* const Far = Shadow->getChildByName("sweep_3");
						InContext.Expect(Far != nullptr, "the sweep reaches its far end");
						if (!Far)
						{
							return;
						}
						const model::DepthLookSettings& Look = Settings;
						const float Foot = GameContext::Get<DepthLook>().IsTiltEnabled() ? Look.GetCamera().GetSideHeight(Look.GetHeights().GetCaster(model::DepthCaster::Hull)) * TileSize : 0.0f;
						const cocos2d::Vec2 Middle(Shadow->getContentSize().width * 0.5f, Shadow->getContentSize().height * 0.5f);
						const cocos2d::Vec2 Fall = Hull->getParent()->convertToNodeSpace(Shadow->convertToWorldSpace(Middle + Far->getPosition())) - Hull->getPosition() + cocos2d::Vec2(0.0f, Foot);
						InContext.Expect(std::abs(Fall.x - Expected.X) < 0.05f && std::abs(Fall.y - Expected.Y) < 0.05f, "it falls away from the light by the hull and turret height");
						InContext.Expect(Expected.X > 0.0f && Expected.Y < 0.0f, "with the default light it falls down and to the right, like the walls");
						InContext.Expect(Shadow->getChildByName("track_left") != nullptr, "the tracks are part of the silhouette"); });

	InSuite.Add("Depth look: a small caster's ground shadow falls by its height, in any rotation, and further when it rises", [](TestContext& InContext)
		{
						int& ArtStyle = GameContext::Get<ProfileManager>().Get().ArtStyle;
						const int SavedStyle = ArtStyle;
						ArtStyle = static_cast<int>(EArtStyle::Look3D);
						GameContext::Get<SpriteLight>().ClearFlashes();
						Vehicle* const CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							ArtStyle = SavedStyle;
							return;
						}
						cocos2d::Sprite* const Hull = static_cast<cocos2d::Sprite*>(tests::NodeOf(*CurrentTank));
						cocos2d::Sprite* const Caster = cocos2d::Sprite::createWithSpriteFrame(Hull->getSpriteFrame());
						constexpr float GroundScale = 2.0f;
						Caster->setScale(GroundScale);
						Caster->setRotation(90.0f);
						Caster->setPosition(TileSize * 6.5f, TileSize * 6.5f);
						Hull->getParent()->addChild(Caster);
						view::cocos::GroundShadow::Attach(*Caster, model::DepthCaster::Pickup);
						const cocos2d::Sprite* const Shadow = view::cocos::GroundShadow::Find(*Caster);
						const auto FallOf = [Caster, Shadow]()
							{
								const cocos2d::Vec2 Center(Shadow->getContentSize().width * 0.5f, Shadow->getContentSize().height * 0.5f);
								return Caster->getParent()->convertToNodeSpace(Shadow->convertToWorldSpace(Center)) - Caster->getPosition();
							};
						const model::DepthLookSettings& Settings = GameContext::Get<DepthLook>().GetSettings();
						const float Height = Settings.GetHeights().GetCaster(model::DepthCaster::Pickup);
						const view::cocos::ShadowLayer* const Layer = view::cocos::ShadowLayer::GetCurrent();
						InContext.Expect(Shadow != nullptr && (Shadow->isVisible() || (Layer && Layer->IsRegistered(*Shadow))), "the caster gets a ground shadow, drawn by itself or by the shadow layer");
						if (Shadow)
						{
							const model::Vec2f Expected = Settings.GetSpriteShadow(Height) * (TileSize * 0.5f); // the stretched shadow is centred half way
							const cocos2d::Vec2 Fall = FallOf();
							InContext.Expect(std::abs(Fall.x - Expected.X) < 0.05f && std::abs(Fall.y - Expected.Y) < 0.05f, "a turned caster's shadow still falls away from the light");
							Caster->setScale(GroundScale * 1.5f);
							Advance(0.05f);
							const model::Vec2f Higher = Settings.GetSpriteShadow(Height + 0.5f) * (TileSize * 0.5f); // the stretched shadow is centred half way
							const cocos2d::Vec2 Raised = FallOf();
							InContext.Expect(std::abs(Raised.x - Higher.X) < 0.05f && std::abs(Raised.y - Higher.Y) < 0.05f, "drawn half again as large, it is half a tile up and its shadow falls further");
							InContext.ExpectNear(Shadow->getScale() * Caster->getScale(), GroundScale * Settings.GetHeights().GetShadowScale(model::DepthCaster::Pickup), 0.001f, "the shadow keeps its ground size");
							view::cocos::GroundShadow::Attach(*Caster, model::DepthCaster::Wreck);
							Advance(0.05f);
							const cocos2d::Sprite* const Rebased = view::cocos::GroundShadow::Find(*Caster);
							InContext.Expect(Rebased != nullptr && std::abs(Rebased->getScale() - Settings.GetHeights().GetShadowScale(model::DepthCaster::Wreck)) < 0.001f, "attached again after a resize, the new size is the ground size (no false lift), at the caster's shadow scale");
						}
						Caster->removeFromParent();
						ArtStyle = SavedStyle; });

	InSuite.Add("Depth look: moving casters draw their shadows through one shadow layer at full strength, hidden in the main pass", [](TestContext& InContext)
		{
						int& ArtStyle = GameContext::Get<ProfileManager>().Get().ArtStyle;
						const int SavedStyle = ArtStyle;
						ArtStyle = static_cast<int>(EArtStyle::Look3D);
						Vehicle* const CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						Advance(0.05f);
						ArtStyle = SavedStyle;
						if (!CurrentTank)
						{
							return;
						}
						cocos2d::Sprite* const Hull = static_cast<cocos2d::Sprite*>(tests::NodeOf(*CurrentTank));
						view::cocos::ShadowLayer* const Layer = view::cocos::ShadowLayer::Find(*Hull->getParent());
						InContext.Expect(Layer != nullptr, "the tank's layer gets one shadow layer");
						if (!Layer)
						{
							return;
						}
						cocos2d::Sprite* const Caster = cocos2d::Sprite::createWithSpriteFrame(Hull->getSpriteFrame());
						Hull->getParent()->addChild(Caster);
						view::cocos::GroundShadow::Attach(*Caster, model::DepthCaster::Pickup);
						cocos2d::Sprite* const Shadow = view::cocos::GroundShadow::Find(*Caster);
						if (view::cocos::ShadowLayer::GetCurrent() == Layer)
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

	
}
} // namespace game::tests
