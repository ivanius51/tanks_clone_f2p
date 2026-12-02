#include "tests/unit/engine/DepthLookTests.h"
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

	
}
} // namespace game::tests
