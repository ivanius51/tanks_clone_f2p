#include "tests/unit/engine/MovementTests.h"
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
#include "model/combat/LevelOutcome.h"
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
void AddMovementTests(TestSuite& InSuite)
{
	InSuite.Add("Display: HD textures map to their folder", [](TestContext& InContext)
		{
						const TextureQualityConfig& Config{ GetTextureQualityConfig() };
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
						const bool bWasHd{ IsHdTextures() };
						const std::string Atlas{ "atlas.player" };
						const std::string AtlasFile{ "textures/player.plist" };
						const std::string Frame{ "player_tank" };

						ApplyHdTextures(false);
						InContext.ExpectNear(cocos2d::Director::getInstance()->getContentScaleFactor(), GetTextureQualityConfig().ContentScale, 0.001f, "SD: content scale stays fixed");
						InContext.ExpectEqual(GameContext::Get<ResourceManager>().GetAtlasLoadedPath(Atlas), AtlasFile, "SD atlas loaded");
						cocos2d::SpriteFrame* SdFrame{ cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Frame) };
						InContext.Expect(SdFrame != nullptr, "SD frame");
						const cocos2d::Size SdSize{ SdFrame ? SdFrame->getOriginalSize() : cocos2d::Size::ZERO };

						ApplyHdTextures(true);
						const TextureQualityConfig& Config{ GetTextureQualityConfig() };
						InContext.ExpectNear(cocos2d::Director::getInstance()->getContentScaleFactor(), Config.ContentScale, 0.001f, "HD: content scale stays fixed");
						InContext.ExpectEqual(GameContext::Get<ResourceManager>().GetAtlasLoadedPath(Atlas), MapAtlasPath(AtlasFile, true, Config), "HD atlas loaded");
						cocos2d::SpriteFrame* HdFrame{ cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Frame) };
						InContext.Expect(HdFrame != nullptr, "HD frame");
						if (HdFrame)
						{
							InContext.ExpectNear(HdFrame->getOriginalSize().width, SdSize.width, 0.5f, "same width in points");
							InContext.ExpectNear(HdFrame->getOriginalSize().height, SdSize.height, 0.5f, "same height in points");
							InContext.ExpectNear(HdFrame->getOriginalSizeInPixels().width, SdSize.width * Config.HdScale, 0.5f, "more pixels");
						}
						ApplyHdTextures(bWasHd); });


	InSuite.Add("Display: SD textures are enlarged to the content scale with the same size in points", [](TestContext& InContext)
		{
						const ETextureQuality WasQuality{ GetTextureQuality() };
						const std::string Frame{ "player_tank" };
						ApplyTextureQuality(ETextureQuality::Hd);
						cocos2d::SpriteFrame* HdFrame{ cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Frame) };
						const cocos2d::Size HdSize{ HdFrame ? HdFrame->getOriginalSize() : cocos2d::Size::ZERO };
						ApplyTextureQuality(ETextureQuality::Sd);
						const TextureQualityConfig& Config{ GetTextureQualityConfig() };
						InContext.ExpectNear(cocos2d::Director::getInstance()->getContentScaleFactor(), Config.ContentScale, 0.001f, "content scale stays fixed");
						cocos2d::SpriteFrame* SdFrame{ cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Frame) };
						InContext.Expect(SdFrame != nullptr, "SD frame");
						if (SdFrame)
						{
							InContext.ExpectNear(SdFrame->getOriginalSize().width, HdSize.width, 0.5f, "same width in points");
							InContext.ExpectNear(SdFrame->getOriginalSizeInPixels().width, HdSize.width * Config.ContentScale, 0.5f, "pixels match the content scale");
						}
						ApplyTextureQuality(WasQuality); });

	InSuite.Add("Display: switching SD, HD and SD keeps label font atlases valid", [](TestContext& InContext)
		{
						const bool bWasHd{ IsHdTextures() };
						ApplyHdTextures(false);
						constexpr float DesignFontSize{ 24.0f };
						cocos2d::TTFConfig FontConfig(PathOf(ids::fonts::Plain, model::ResourceKind::Font).c_str(), DesignFontSize * view::cocos::widgets::GetUiScale());
						cocos2d::Label* MenuLabel{ view::cocos::widgets::CreateLabel("Continue", DesignFontSize, cocos2d::Color3B::WHITE, false) };
						cocos2d::Director::getInstance()->getRunningScene()->addChild(MenuLabel);
						const cocos2d::Size SdSize{ MenuLabel->getContentSize() };
						float SdLineHeight{ 0.0f };

						const auto CheckAtlas = [&](const std::string_view InStep)
							{
								const float Scale = cocos2d::Director::getInstance()->getContentScaleFactor();
								// The cache lends the atlas without a reference: releasing it here would free it under the label.
								cocos2d::FontAtlas* Atlas{ cocos2d::FontAtlasCache::getFontAtlasTTF(&FontConfig) };
								InContext.Expect(Atlas != nullptr, std::string(InStep) + ": atlas exists");
								InContext.Expect(MenuLabel->getFontAtlas() == Atlas, std::string(InStep) + ": the label uses the cached atlas");
								if (Atlas)
								{
									const float LineHeightInPoints{ Atlas->getLineHeight() / Scale };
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

						const bool bVsync{ IsVerticalSyncEnabled() };
						SetVerticalSyncEnabled(true);
						InContext.Expect(GetVerticalSyncInterval() != 0, "the driver has vertical sync on");
						SetVerticalSyncEnabled(false);
						InContext.Expect(GetVerticalSyncInterval() <= 0, "and off");
						SetVerticalSyncEnabled(bVsync);

						const float CurrentVolume{ GameContext::Get<AudioManager>().GetVolume() };
						GameContext::Get<AudioManager>().SetVolume(0.4f);
						InContext.ExpectNear(GameContext::Get<AudioManager>().GetVolume(), 0.4f, 0.001f, "the effects volume");
						GameContext::Get<AudioManager>().SetVolume(CurrentVolume); });

	InSuite.Add("Display: a level's frame rate limit is applied, menus run at 60", [](TestContext& InContext)
		{
						auto DirectorInstance{ cocos2d::Director::getInstance() };
						ApplyFpsLimit(30);
						InContext.ExpectNear(static_cast<float>(DirectorInstance->getAnimationInterval()), 1.0f / 30.0f, 0.0001f, "30 FPS");
						ApplyFpsLimit(0);
						InContext.Expect(DirectorInstance->getAnimationInterval() < 1.0 / 500.0, "unlimited");
						ApplyMenuFrameRate();
						InContext.ExpectNear(static_cast<float>(DirectorInstance->getAnimationInterval()), 1.0f / MenuFps, 0.0001f, "the menu rate"); });
}
} // namespace game::tests
