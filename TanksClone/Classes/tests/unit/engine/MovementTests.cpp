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
	InSuite.Add("Weapons: a held trigger fires the cannon once, until auto-fire is bought for it", [](TestContext& InContext)
		{
						Vehicle* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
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


	InSuite.Add("Weapons: a held trigger keeps an auto-fire gun firing each time it is ready, until released", [](TestContext& InContext)
		{
						Vehicle* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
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

	InSuite.Add("GameEvents: a killed object emits object.killed for its own subject, and listeners can be removed", [](TestContext& InContext)
		{
						Vehicle* Victim = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						Vehicle* Other = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", cocos2d::Vec2(TileSize * 6.5f, TileSize * 4.5f));
						if (!Victim || !Other)
						{
							return;
						}
						model::GameEvents& Events = GameContext::Get<model::GameEvents>();
						int Mine = 0;
						int Any = 0;
						const model::GameEvents::ListenerId MineId = Events.Listen("object.killed", [&Mine](const model::GameEvent&) { ++Mine; }, Victim->GetEventSubject());
						const model::GameEvents::ListenerId AnyId = Events.Listen("object.killed", [&Any](const model::GameEvent&) { ++Any; });
						Other->ApplyDamage(100000, ETeam::Player);
						InContext.Expect(Mine == 0 && Any == 1, "another object's death reaches only the open listener");
						Victim->ApplyDamage(100000, ETeam::Player);
						InContext.Expect(Mine == 1 && Any == 2, "its own death reaches both");
						Events.Unlisten(MineId);
						Events.Unlisten(AnyId); });

	InSuite.Add("LevelOutcome: the first ending counts, later ones are ignored", [](TestContext& InContext)
		{
						model::LevelOutcome Outcome;
						InContext.Expect(!Outcome.IsFinished() && Outcome.GetLoseReason() == "RESULT_TANK_LOST", "a new level is running, the default reason is the tank");
						Outcome.SetLoseReason("RESULT_BASE_LOST");
						InContext.Expect(Outcome.Finish(false), "the first ending is taken");
						InContext.Expect(!Outcome.Finish(true), "a second one is not");
						InContext.Expect(Outcome.IsFinished() && !Outcome.WasWon() && Outcome.GetLoseReason() == "RESULT_BASE_LOST", "the level stays lost with its reason");
						InContext.Expect(*Outcome.GetFinishedFlag(), "the shared flag follows"); });

	InSuite.Add("LevelOutcome: the result becomes due once after its delay, or at once when skipped", [](TestContext& InContext)
		{
						model::LevelOutcome Outcome;
						Outcome.Finish(true);
						Outcome.StartResultTimer(1.0f);
						InContext.Expect(!Outcome.UpdateResultTimer(0.4f) && Outcome.IsResultPending(), "not yet");
						InContext.Expect(Outcome.UpdateResultTimer(0.7f) && !Outcome.IsResultPending(), "due after the delay");
						InContext.Expect(!Outcome.UpdateResultTimer(5.0f), "due only once");
						Outcome.StartResultTimer(10.0f);
						InContext.Expect(Outcome.SkipResultTimer() && !Outcome.UpdateResultTimer(20.0f), "skipping takes it out of the timer");
						InContext.Expect(!Outcome.SkipResultTimer(), "nothing left to skip"); });

	InSuite.Add("Movement: a frozen tank (the garage preview) ignores move orders and stands still", [](TestContext& InContext)
		{
						Vehicle* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->Control(ECommandType::MoveForward);
						CurrentTank->SetFrozen(true);
						CurrentTank->Control(ECommandType::MoveLeft);
						const model::Vec2f Start = CurrentTank->GetPosition();
						Advance(0.5f);
						const model::Vec2f End = CurrentTank->GetPosition();
						InContext.Expect(std::fabs(End.X - Start.X) < 0.01f && std::fabs(End.Y - Start.Y) < 0.01f, "it did not move"); });

	InSuite.Add("Movement: two tanks stuck inside each other can drive apart, but not deeper in", [](TestContext& InContext)
		{
						const cocos2d::Vec2 Center(TileSize * 4.5f, TileSize * 4.5f);
						Vehicle* First = CreateTankAt(InContext, PlayerTankPath(), Center);
						Vehicle* Second = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", Center + cocos2d::Vec2(10.0f, 0.0f));
						if (!First || !Second)
						{
							return;
						}
						InContext.Expect(OverlapArea(*First, *Second) > 0.0f, "they overlap at the start");
						InContext.Expect(First->CanMoveTo(view::cocos::FromCocos(Center - cocos2d::Vec2(8.0f, 0.0f))), "a step away from the other tank is allowed");
						InContext.Expect(!First->CanMoveTo(view::cocos::FromCocos(Center + cocos2d::Vec2(8.0f, 0.0f))), "a step deeper into it is not");

						Vehicle* Third = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", Center - cocos2d::Vec2(TileSize, 0.0f));
						InContext.Expect(Third && !Third->CanMoveTo(view::cocos::FromCocos(Center - cocos2d::Vec2(TileSize - 24.0f, 0.0f))), "a free tank still cannot drive into another"); });

	InSuite.Add("Movement: tanks inside each other separate by themselves, but not into a wall", [](TestContext& InContext)
		{
						const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
						const cocos2d::Vec2 Center(TileSize * 4.5f, TileSize * 4.5f);
						Vehicle* First = CreateTankAt(InContext, PlayerTankPath(), Center);
						Vehicle* Second = CreateTankAt(InContext, PlayerTankPath(), Center);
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
						Vehicle* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f + 20.0f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						Advance(0.3f);
						const float StartX = view::cocos::ToCocos(CurrentTank->GetPosition()).x;

						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveForward));
						Advance(1.0f);
						InContext.ExpectNear(view::cocos::ToCocos(CurrentTank->GetPosition()).x, StartX, 0.01f, "the same column after the turn and a second of driving");
						InContext.Expect(view::cocos::ToCocos(CurrentTank->GetPosition()).y > TileSize * 5.5f, "it drove ahead");
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::Stop)); });

	// Stone at columns 3 and 5 of row 6 leaves a one-tile gap at column 4; the tank comes from below.
	auto GapTest = [](TestContext& InContext, const float InOffset) -> float
	{
		const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
		CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", cocos2d::Vec2(TileSize * 3.5f, TileSize * 6.5f));
		CreateWall(InContext, "configs/objects/spawnables/walls/stone.json", cocos2d::Vec2(TileSize * 5.5f, TileSize * 6.5f));
		Vehicle* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f + InOffset, TileSize * 4.5f));
		if (!CurrentTank)
		{
			return 0.0f;
		}
		CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveForward));
		Advance(1.5f);
		CurrentTank->OnCommandReceived(GameCommand(ECommandType::Stop));
		return view::cocos::ToCocos(CurrentTank->GetPosition()).y;
	};

	InSuite.Add("Movement: a tank catching the corner of a gap slides into it", [GapTest](TestContext& InContext)
		{
						const float Y = GapTest(InContext, 14.0f);
						InContext.Expect(Y > TileSize * 7.5f, "it got through the one-tile gap (y " + std::to_string(static_cast<int>(Y)) + ")"); });

	InSuite.Add("Movement: a tank mostly against a wall (its round side past the corner) does not slide, it stops", [GapTest](TestContext& InContext)
		{
						const float Y = GapTest(InContext, 52.0f);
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
						EnemySpawner CurrentSpawner(GetSandbox(InContext), model::RectF(0, 0, GridColumns * TileSize, GridRows * TileSize), CurrentLevel, { { tiles::EnemySpawn,{ view::cocos::FromCocos(Point) } } });
						TArray<Vehicle*> CurrentEnemies;
						CurrentSpawner.OnSpawned = [&CurrentEnemies](Vehicle& InTank) { CurrentEnemies.PushBack(&InTank); };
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
						GetSandbox(InContext)->stopAllActions(); });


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
