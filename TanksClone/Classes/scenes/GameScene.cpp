#include "game/fx/HeightShadowLayer.h"
#include "game/fx/ShockwaveLayer.h"
#include "scenes/GameScene.h"
#include "ui/CocosConvert.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string_view>

#include "core/BuildInfo.h"
#include "core/ConfigReader.h"
#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/control/CommandsManager.h"
#include "platform/cocos/CocosClockDriver.h"
#include "core/JsonConfigNode.h"
#include "core/ResourceIds.h"
#include "game/EventReport.h"
#include "game/control/PlayerInputController.h"
#include "game/fx/GradeLayer.h"
#include "game/ai/TankAi.h"
#include "model/base/ConfigNode.h"
#include "game/objects/Pickup.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "game/ResourceManifest.h"
#include "model/base/Log.h"
#include "scenes/EditorScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SceneUtils.h"
#include "scenes/UpgradesScene.h"
#include "model/editor/CustomLibrary.h"
#include "model/combat/DeathPenalty.h"
#include "model/combat/GameEvents.h"
#include "model/render/MapCamera.h"
#include "model/base/Random.h"
#include "model/base/Scheduler.h"
#include "model/base/SimulationClock.h"
#include "services/AchievementManager.h"
#include "services/AudioManager.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "model/editor/EditorLibrary.h"
#include "model/editor/LightControlRules.h"
#include "model/editor/LightFeatureTable.h"
#include "model/editor/LitClassesWriter.h"
#include "services/GroundManager.h"
#include "services/LevelLegendManager.h"
#include "services/HoverManager.h"
#include "services/MusicManager.h"
#include "services/DifficultyManager.h"
#include "services/DisplaySettings.h"
#include "services/ProfileManager.h"
#include "ui/GraphicsBenchmark.h"
#include "services/ResourceManager.h"
#include "services/StringsManager.h"
#include "services/UpgradeManager.h"
#include "services/UiStyle.h"
#include "templates/TContainers.h"
#include "ui/ActionListener.h"
#include "ui/Background.h"
#include "ui/RenderOrder.h"
#include "ui/ForestSpriteLayer.h"
#include "ui/ForestTileLayer.h"
#include "ui/TileMergeView.h"
#include "view/cocos/HeadlessVisuals.h"
#include "ui/Hud.h"
#include "ui/LayoutWidget.h"
#include "ui/WidgetFactory.h"
#include "ui/SettingsPanel.h"
#include "ui/MenuBuilder.h"
#include "ui/Widgets.h"
#include "templates/TStoredString.h"

namespace game::view::cocos
{

namespace
{
	void ApplyLevelLook(const LevelData& InLevel, const std::string& InTileset)
	{
		DepthLook& Depth = GameContext::Get<DepthLook>();
		Depth.SetLevelTileset(InTileset, InLevel.Grade);
		const model::JsonValue& LightValue = InLevel.Extra.IsObject() ? InLevel.Extra.Get("light") : InLevel.Extra;
		if (!LightValue.IsObject())
		{
			return;
		}
		const JsonConfigNode LightNode{ LightValue, "level light" };
		Depth.SetLevelLight(&LightNode);
	}

	std::string FormatTuneValue(const float InValue)
	{
		char Buffer[16];
		std::snprintf(Buffer, sizeof(Buffer), "%.2f", InValue);
		return Buffer;
	}

	/** Earlier attempts at one level, kept while the game runs. */
	struct GhostBook
	{
		std::string Level;
		TArray<model::GhostTrack> Attempts;
	};
	GhostBook GGhosts;
	constexpr std::size_t MaxGhosts = 12;

	const model::DifficultyDef& CurrentDifficulty()
	{
		return GameContext::Get<DifficultyManager>().GetCurrent();
	}

	std::string_view ConfigPath(const model::ResourceId& InConfig)
	{
		return GameContext::Get<ResourceManager>().ResolvePath(InConfig, model::ResourceKind::Config).View();
	}

	bool LoadCampaignLevel(const std::string& InCampaignId, const int InPosition, LevelData& OutLevel)
	{
		const ports::IStorage& Storage = GameContext::Get().GetStorage();
		model::CustomLibrary Library;
		Library.Load(Storage);
		const model::CampaignDef* const Found = Library.FindCampaign(InCampaignId);
		if (!Found || InPosition < 0 || InPosition >= static_cast<int>(Found->LevelIds.Size()))
		{
			return false;
		}
		FPersistentString LevelId = Found->LevelIds[InPosition];
		const std::optional<std::string> Text = Storage.ReadText(model::CustomLibrary::LevelFileName(LevelId));
		const std::string ConfigId = "custom." + LevelId.ToString();
		return Text && GameContext::Get<ConfigReader>().LoadConfigText(*Text, ConfigId) && LevelLoader::Load(ConfigId, OutLevel);
	}

	constexpr int KillScore = 100;
	constexpr int KillCoins = 10;
	constexpr int WinCoinsPerLevel = 50;
	constexpr float ResultDelayWin = 15.0f; // time left to pick up the bonuses still on the map
	constexpr int ResultActionTag = 0x7e5;
	constexpr float ResultDelayLose = 1.4f;
	constexpr int ZAiDebug = 100;
	constexpr unsigned FloorSeedShift = 101;
	constexpr unsigned ForestSpriteSeedShift = 211;
	constexpr float AiDebugFontSize = 11.0f;
	constexpr float AiDebugPanelX = 0.01f;
	constexpr float AiDebugPanelY = 0.8f;
	constexpr float AiBotPanelY = 0.45f;
	constexpr float CullMarginTiles = 2.0f;
	constexpr int ZHud = 50;

	// Turns a copy of a drawing into its own shadow.
	void TintAsShadow(cocos2d::Node& InNode, const float InOpacity)
	{
		if (cocos2d::Sprite* const Sprite = dynamic_cast<cocos2d::Sprite*>(&InNode))
		{
			Sprite->setColor(cocos2d::Color3B::BLACK);
			Sprite->setOpacity(static_cast<GLubyte>(Sprite->getOpacity() * InOpacity));
		}
		for (cocos2d::Node* const Child : InNode.getChildren())
		{
			TintAsShadow(*Child, InOpacity);
		}
	}
	constexpr int ZOverlay = 100;

	std::string Text(const std::string& InId)
	{
		return GameContext::Get<StringsManager>().GetString(InId);
	}

	model::JsonValue::Object PositionOverride(const cocos2d::Vec2& InPosition)
	{
		model::JsonValue::Object Overrides;
		Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ InPosition.x, InPosition.y }));
		return Overrides;
	}
}

cocos2d::Scene* GameScene::CreateScene(const int InLevelIndex)
{
	return create(InLevelIndex, Origin::Menu);
}

cocos2d::Scene* GameScene::CreateScene(const int InLevelIndex, ResourceHolder InPreloaded)
{
	return create(InLevelIndex, Origin::Menu, nullptr, true, &InPreloaded);
}

cocos2d::Scene* GameScene::CreateCustomScene(const Origin InOrigin)
{
	return create(CustomLevel, InOrigin);
}

cocos2d::Scene* GameScene::CreateCampaignScene(const std::string& InCampaignId, const int InPosition)
{
	const CampaignRef Reference{ InCampaignId, InPosition };
	return create(CustomLevel, Origin::Menu, nullptr, true, nullptr, &Reference);
}

cocos2d::Scene* GameScene::CreateCampaignScene(FPersistentString InCampaignId, const int InPosition)
{
	std::string CampaignId = InCampaignId.ToString();
	const CampaignRef Reference{ CampaignId, InPosition };
	return create(CustomLevel, Origin::Menu, nullptr, true, nullptr, &Reference);
}

cocos2d::Scene* GameScene::CreateForTest(const LevelData& InLevel, const bool bInWithBot)
{
	return create(CustomLevel, Origin::Menu, &InLevel, bInWithBot);
}

void GameScene::AddPauseButton(const std::string& InTitle, const TFunction<void(), UiCallbackInlineSize>& InAction)
{
	ExtraPauseButtons.EmplaceBack(InTitle, InAction);
}

bool GameScene::IsFinished() const
{
	return bFinished;
}

bool GameScene::WasWon() const
{
	return bWon;
}

float GameScene::GetElapsed() const
{
	return Elapsed;
}

const model::GameSession& GameScene::GetSession() const
{
	return Session;
}

const EnemySpawner* GameScene::GetSpawner() const
{
	return Spawner.Get();
}

void GameScene::SetBotMode(const EBotMode InMode)
{
	if (Bot)
	{
		Bot->SetMode(InMode);
	}
}

const PlayerBot* GameScene::GetBot() const
{
	return Bot.Get();
}

GameScene* GameScene::create(const int InLevelIndex, const Origin InOrigin, const LevelData* const InProvided, const bool bInWithBot, ResourceHolder* const InPreloaded,
	const CampaignRef* const InCampaign)
{
	GameScene* NewGameScene = new (std::nothrow) GameScene();
	if (NewGameScene && NewGameScene->init(InLevelIndex, InOrigin, InProvided, bInWithBot, InPreloaded, InCampaign))
	{
		NewGameScene->autorelease();
		return NewGameScene;
	}
	CC_SAFE_DELETE(NewGameScene);
	return nullptr;
}

bool GameScene::IsCustom() const
{
	return LevelIndex == CustomLevel;
}

bool GameScene::init(const int InLevelIndex, const Origin InOrigin, const LevelData* const InProvided, const bool bInWithBot, ResourceHolder* const InPreloaded,
	const CampaignRef* const InCampaign)
{
	if (!Scene::init())
	{
		return false;
	}

	LevelIndex = InLevelIndex;
	OpenedFrom = InOrigin;
	if (InCampaign)
	{
		Campaign = *InCampaign;
	}

	ReplayRequest Request = ReplaySession::TakeRequest();
	const bool bFromReplay = !InProvided && Request.Playback.Has() && !Request.Playback.Get().Preconditions.LevelData.empty();

	bool CurrentbLoaded = false;
	if (bFromReplay)
	{
		// The recording carries its level, whatever was opened.
		const model::ReplayPreconditions& Before = Request.Playback.Get().Preconditions;
		LevelIndex = Before.LevelIndex;
		CurrentbLoaded = GameContext::Get<ConfigReader>().LoadConfigText(Before.LevelData, "replay_level") && LevelLoader::Load("replay_level", Level);
	}
	else if (InProvided)
	{
		Level = *InProvided;
		CurrentbLoaded = LevelLoader::Validate(Level).empty();
		if (Level.Waves.IsEmpty())
		{
			// Same as the loader does for the simple form of a level.
			Wave CurrentWave;
			CurrentWave.MaxAlive = Level.MaxAlive;
			CurrentWave.Interval = Level.SpawnInterval;
			CurrentWave.Entries.PushBack({ tiles::EnemySpawn, Level.TotalEnemies });
			Level.Waves.PushBack(CurrentWave);
		}
		bTestRun = true;
		bShowAiDebug = true; // test runs keep the bot log (bot_*.log) and show the decisions
		if (bInWithBot)
		{
			Bot.Reset(new PlayerBot());
		}
	}
	else if (IsCampaignLevel())
	{
		CurrentbLoaded = LoadCampaignLevel(Campaign.Id, Campaign.Position, Level);
	}
	else
	{
		CurrentbLoaded = IsCustom() ? LevelLoader::LoadCustom(Level) : LevelLoader::Load(LevelLoader::BuiltinId(InLevelIndex), Level);
	}
	if (!CurrentbLoaded)
	{
		return false;
	}
	StartReplay(std::move(Request));
	const ResourceManifest Manifest;
	if (InPreloaded)
	{
		Resources.Reset(new ResourceHolder(std::move(*InPreloaded)));
	}
	else
	{
		Resources.Reset(new ResourceHolder());
		const ResourceSet Needed = Manifest.GetLevelResources(Level, GameContext::Get<AudioManager>().IsEnabled());
		for (const std::string& CurrentAtlas : Needed.Atlases)
		{
			Resources->AddAtlas(CurrentAtlas);
		}
		for (const std::string& CurrentSound : Needed.Sounds)
		{
			Resources->AddSound(CurrentSound);
		}
	}
	Tileset = Manifest.GetTilesetName(Level.Tileset);
	ApplyLevelLook(Level, Tileset);

	Playfield = cocos2d::Rect(0, 0, Level.GetColumnCount() * TileSize, Level.GetRowCount() * TileSize);
	if (!bTestRun)
	{
		for (Wave& CurrentWave : Level.Waves)
		{
			for (WaveEntry& Entry : CurrentWave.Entries)
			{
				Entry.Count = model::DifficultyBook::ScaleCount(Entry.Count, CurrentDifficulty().SpawnCount);
			}
		}
	}
	Session.TotalEnemies = LevelLoader::GetTotalEnemies(Level);

	Session.LevelName = Text(Level.Name);

	addChild(widgets::CreateScreenBackground(), -1);

	// The playfield sits above the player's panel; everything in it uses its own coordinates.
	PlayClip = cocos2d::ClippingRectangleNode::create(Playfield);
	PlayClip->setPosition(0, BottomHudHeight);
	addChild(PlayClip, 1);
	PlayArea = Node::create();
	PlayClip->addChild(PlayArea);
	const model::TileMergeSettings MergeSettings = LoadTileMergeSettings();
	// Headless visuals draw nothing but rectangles: no baked floor or wall merging either.
	const bool bMerge = MergeSettings.IsEnabled() && !view::cocos::AreVisualsHeadless();
	const bool bForestTiles = !MergeSettings.IsEnabled() && !view::cocos::AreVisualsHeadless() && !MergeSettings.GetTexturePath().empty();
	AppliedQuality = GameContext::Get<ProfileManager>().Get().GraphicsQualityLevel;
	// A level's own seed wins; otherwise the run's seed plus the level number: the look differs between runs, never within one.
	static const unsigned RunSeed = static_cast<unsigned>(model::GameRandom().GetSeed());
	const unsigned MergeSeed = Level.Seed ? *Level.Seed : (IsCustom() ? 7u : RunSeed + static_cast<unsigned>(InLevelIndex + 1));
	PlayArea->addChild(CreateBackground(MergeSeed, Tileset, Level.GetColumnCount(), Level.GetRowCount(), Level.Ground, GameContext::Get<LevelLegendManager>().Get(), bMerge, !bForestTiles ? "" : (MergeSettings.HasGroundArt() ? "forest water dirt road" : "forest")), view::cocos::GetZOrder(model::RenderLayer::Floor));
	const TArray<std::uint8_t> ForestMask = BuildGroundMask(model::MergeMaterial::Forest);
	if (bForestTiles)
	{
		for (const model::MergeMaterial Material : { model::MergeMaterial::Water, model::MergeMaterial::Dirt, model::MergeMaterial::Road })
		{
			if (!MergeSettings.HasGroundArt())
			{
				break;
			}
			if (cocos2d::Node* const Cells = view::cocos::ForestTileLayer::CreatePictured(MergeSettings, Material, Level.GetColumnCount(), Level.GetRowCount(), BuildGroundMask(Material)))
			{
				PlayArea->addChild(Cells, view::cocos::GetZOrder(model::RenderLayer::Floor));
			}
		}
		if (cocos2d::Node* const Trees = view::cocos::ForestTileLayer::CreateGround(MergeSettings, Level.GetColumnCount(), Level.GetRowCount(), ForestMask))
		{
			PlayArea->addChild(Trees, view::cocos::GetZOrder(model::RenderLayer::Floor));
		}
	}

	if (bMerge)
	{
		FloorMerge = CreateFloorMerge(MergeSettings, MergeSeed);
		PlayArea->addChild(FloorMerge, view::cocos::GetZOrder(model::RenderLayer::Floor));
	}

	World = Node::create();
	PlayArea->addChild(World, 1);
	// Leaves stand about a tile above the ground; their shadow is what the same light throws from there.
	constexpr float CanopyHeightTiles = 1.0f;
	DepthLook& Look = GameContext::Get<DepthLook>();
	const model::Vec2f LeafFall = Look.GetSettings().GetScreenShadow(CanopyHeightTiles) * TileSize;
	const cocos2d::Vec2 CanopyFall(LeafFall.X, LeafFall.Y);
	const float CanopyShade = Look.IsShadowEnabled() ? Look.GetSettings().GetLight().GetShadowOpacity() * 0.8f : 0.0f;
	if (FloorMerge)
	{
		cocos2d::Node* const CanopyLayer = Node::create();
		World->addChild(CanopyLayer, view::cocos::GetZOrder(model::RenderLayer::Canopy));
		FloorMerge->SetCanopyShadow(CanopyFall, CanopyShade);
		FloorMerge->SetCanopyParent(CanopyLayer);
		FloorMerge->SetCanopyWalls(BuildWallMask());
		AddForestSprites(MergeSettings, CanopyLayer, MergeSeed);
	}
	if (bForestTiles)
	{
		// the square cells have no ragged rim to lap onto a wall: wall cells get no leaves at all
		TArray<std::uint8_t> Open = ForestMask;
		const TArray<std::uint8_t> Walls = BuildWallMask();
		for (std::size_t Cell = 0; Cell < Open.Size() && Cell < Walls.Size(); ++Cell)
		{
			Open[Cell] = Walls[Cell] ? 0 : Open[Cell];
		}
		if (cocos2d::Node* const Leaves = view::cocos::ForestTileLayer::CreateCanopy(MergeSettings, Level.GetColumnCount(), Level.GetRowCount(), Open))
		{
			World->addChild(Leaves, view::cocos::GetZOrder(model::RenderLayer::Canopy));
		}
		if (cocos2d::Node* const Shade = view::cocos::ForestTileLayer::CreateCanopy(MergeSettings, Level.GetColumnCount(), Level.GetRowCount(), Open); Shade && CanopyShade > 0.0f)
		{
			TintAsShadow(*Shade, CanopyShade);
			Shade->setPosition(Shade->getPosition() + CanopyFall);
			World->addChild(Shade, view::cocos::GetZOrder(model::RenderLayer::Canopy, -1));
		}
	}
	if (bMerge)
	{
		WallMerge = TileMergeView::Create(MergeSettings, Level.GetColumnCount(), Level.GetRowCount(), MergeSeed, MergeSettings.GetSubdivision());
		cocos2d::Node* const ShadowLayer = Node::create();
		World->addChild(ShadowLayer, view::cocos::GetZOrder(model::RenderLayer::WallShadows));
		WallMerge->SetShadowParent(ShadowLayer);
		cocos2d::Node* const Overhang = Node::create();
		World->addChild(Overhang, view::cocos::GetZOrder(model::RenderLayer::Canopy, -2));
		WallMerge->SetOverhangParent(Overhang);
		World->addChild(WallMerge, view::cocos::GetZOrder(model::RenderLayer::Walls));
		if (HeightShadowLayer* const Heights = HeightShadowLayer::Create(*WallMerge, *ShadowLayer))
		{
			World->addChild(Heights, view::cocos::GetZOrder(model::RenderLayer::WallShadows));
		}
	}
	World->addChild(GradeLayer::Create(*PlayClip, Playfield.size), view::cocos::GetZOrder(model::RenderLayer::Grade));
	BattleLights.Attach(*World);
	World->addChild(ShockwaveLayer::Create(), view::cocos::GetZOrder(model::RenderLayer::Grade, 1));
	GameContext::Get<model::GameEvents>().Clear();
	GameContext::Get<model::Scheduler>().Clear();
	FTransientString::ClearTransientStrings();

	addChild(Hud::create(&Session), ZHud);

	model::GroundMap Floor;
	Floor.Build(Level.Ground, GameContext::Get<LevelLegendManager>().Get(), Level.GetColumnCount(), Level.GetRowCount());
	GameContext::Get<GroundManager>().Set(std::move(Floor), TileSize);
	// With preloaded resources the loading screen builds the level a little per frame (LoadStep) to show progress.
	if (InPreloaded)
	{
		return true;
	}
	while (BuildStep())
	{
	}
	FinishInit();
	// Chunks are baked a few per frame otherwise, so the map would draw in over the first frames of play.
	BakeStep(true);
	return true;
}

void GameScene::FinishInit()
{
	// Every wall stands now, so each can tell whether its front face shows.
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([](Wall& InWall)
		{ InWall.Redraw(); });
	if (Replay)
	{
		// From zero before anything is scheduled, and still until the level is entered, so every run starts alike.
		GameContext::Get<model::SimulationClock>().ResetGameplay();
		GameContext::Get<model::SimulationClock>().SetTimeScale(0.0f);
	}
	SpawnPlayer(PlayerSpawn);
	CameraFocus = { PlayerSpawn.x, PlayerSpawn.y };
	UpdateCamera(0.0f);
	if (!bTestRun)
	{
		for (Wave& CurrentWave : Level.Waves)
		{
			CurrentWave.Interval *= CurrentDifficulty().SpawnInterval;
		}
	}
	if (const model::IConfigNode* const DropsNode = GameContext::Get<ConfigReader>().GetConfig(ConfigPath(ids::configs::Drops)).FindChild("drops"))
	{
		Drops.Load(*DropsNode);
	}
	Spawner.Reset(new EnemySpawner(World, Playfield, Level, EnemySpawns));
	Spawner->OnSpawned = [this](Vehicle& InEnemy)
	{
		SetUpEnemy(InEnemy, true);
	};
	if (!Level.Script.IsEmpty())
	{
		Script = MakeUnique<SceneScript>(Level.Script, Level.GetRowCount(), [this](const std::string& InText)
			{ ShowBanner(Text(InText)); });
		Script->SetCounterSource([this](const std::string& InName)
			{
					const TMap<FPersistentString, int> Counters = { { "kills", Session.Kills },{ "defeated", Session.Defeated },{ "pickups", Session.DropsPicked },{ "wave", Session.WaveNumber } };
					auto* const Found = Counters.Find(InName);
					return Found ? *Found : 0; });
		Script->SetInputLockHandler([](const bool bInLocked)
			{ GameContext::Get<PlayerInputController>().SetLocked(bInLocked); });
		Script->SetPlayerSource([this]() -> const Vehicle*
			{ return Player; });
		Script->SetEndLevelHandler([this](const bool bInWon)
			{ Finish(bInWon, bInWon ? ResultDelayWin : ResultDelayLose); });
	}
	Spawner->OnWaveStarted = [this](const int InWave, const int InWaveCount)
	{
		Session.WaveNumber = InWave;
		Session.WaveCount = InWaveCount;
		if (InWaveCount > 1 && InWave == InWaveCount)
		{
			GameContext::Get<MusicManager>().Request(model::MusicMood::Intense);
		}
		if (InWaveCount > 1)
		{
			ShowBanner(Text("WAVE_WORD") + " " + std::to_string(InWave) + "/" + std::to_string(InWaveCount));
		}
	};

	AddActionHandler(this, [this](const model::InputAction InAction)
		{
				if (bFinished)
				{
					if (InAction == model::InputAction::Pause || InAction == model::InputAction::UiBack)
					{
						SkipResultDelay();
					}
					return;
				}
				if (IsPlayback() && InAction >= model::InputAction::SelectItem1 && InAction <= model::InputAction::SelectItem3)
				{
					// 1, 2, 3: half, normal and double speed; effects and animations follow.
					const float Speed = InAction == model::InputAction::SelectItem1 ? 0.5f : (InAction == model::InputAction::SelectItem2 ? 1.0f : 2.0f);
					cocos2d::Director::getInstance()->getScheduler()->setTimeScale(Speed);
					ShowBanner(Text("REPLAY_SPEED") + (Speed < 1.0f ? " x0.5" : (Speed > 1.0f ? " x2" : " x1")));
				}
				else if (InAction == model::InputAction::Pause)
				{
					SetPaused(true);
				}
				else if (InAction == model::InputAction::UiBack && bPaused)
				{
					OnBackKey();
				} }, model::InputContext::Gameplay);
	if constexpr (bHasDebugTools)
	{
		AiDebugLayer = Node::create();
		World->addChild(AiDebugLayer, ZAiDebug);
		AiDebugDraw = cocos2d::DrawNode::create();
		AiDebugLayer->addChild(AiDebugDraw);
		AiDebugPanel = widgets::CreateLabel("", AiDebugFontSize, widgets::colors::Accent(), false);
		AiDebugPanel->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
		const cocos2d::Vec2 Origin = cocos2d::Director::getInstance()->getVisibleOrigin();
		const cocos2d::Size Visible = cocos2d::Director::getInstance()->getVisibleSize();
		AiDebugPanel->setPosition(Origin + cocos2d::Vec2(Visible.width * AiDebugPanelX, Visible.height * AiDebugPanelY));
		AiDebugPanel->setVisible(false);
		addChild(AiDebugPanel, ZHud + 1);
		AiBotPanel = widgets::CreateLabel("", AiDebugFontSize, widgets::colors::Accent(), false);
		AiBotPanel->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
		AiBotPanel->setPosition(Origin + cocos2d::Vec2(Visible.width * AiDebugPanelX, Visible.height * AiBotPanelY));
		AiBotPanel->setVisible(false);
		addChild(AiBotPanel, ZHud + 1);
		AiPanelBackground = cocos2d::DrawNode::create();
		addChild(AiPanelBackground, ZHud);
		AddActionHandler(this, [this](const model::InputAction InAction)
			{
					if (InAction == model::InputAction::ToggleAiDebug)
					{
						bShowAiDebug = !bShowAiDebug;
					}
					if (InAction == model::InputAction::ToggleTileDebug)
					{
						BuildTileDebugPanel();
					}
					if (InAction == model::InputAction::ToggleLightDebug)
					{
						BuildLightDebugPanel();
					} });
	}

	ShowBanner(Text(Level.Name));
	GameContext::Get<AudioManager>().Play(ids::sounds::LevelStart);
	if (Level.Music.empty())
	{
		GameContext::Get<MusicManager>().Request(model::MusicMood::Calm, true);
	}
	else
	{
		GameContext::Get<MusicManager>().PlayTrack(Level.Music);
	}
	if (const model::IConfigNode* const Node = config_refs::GetConfig(ids::configs::TankLook).FindChild("shake"))
	{
		model::ScreenShakeSettings Settings;
		Settings.MaxPixels = Node->GetValueOr("max_pixels", Settings.MaxPixels);
		Settings.FadeSeconds = Node->GetValueOr("fade_seconds", Settings.FadeSeconds);
		Settings.Frequency = Node->GetValueOr("frequency", Settings.Frequency);
		Shake = model::ScreenShake(Settings);
	}
	AttachReplay();
	scheduleUpdate();
}

void GameScene::StartReplay(ReplayRequest InRequest)
{
	ProfileManager& Profiles = GameContext::Get<ProfileManager>();
	model::ReplayPreconditions Before;
	Before.Level = IsCampaignLevel() ? "campaign_" + std::to_string(Campaign.Position) : std::to_string(LevelIndex);
	Before.LevelData = bTestRun ? std::string() : LevelLoader::ToJson(Level);
	Before.LevelIndex = LevelIndex;
	Before.Difficulty = Profiles.Get().Difficulty;
	for (const auto& Upgrade : Profiles.Get().Upgrades)
	{
		Before.Upgrades.PushBack({ std::string(Upgrade.Key.View()), Upgrade.Value });
	}
	if (const int* const Deaths = Profiles.Get().LevelDeaths.Find(LevelIndex))
	{
		Before.LevelDeaths = *Deaths;
	}
	Before.Build = __DATE__ " " __TIME__;
	// Real levels are always recorded; test runs only when asked.
	std::filesystem::path Folder;
	if (!bTestRun)
	{
		const std::string Writable = cocos2d::FileUtils::getInstance()->getWritablePath() + "replays";
		Folder = std::filesystem::path(reinterpret_cast<const char8_t*>(Writable.c_str()));
	}
	Replay = ReplaySession::Create(std::move(InRequest), std::move(Before), Folder);
	if (!Replay)
	{
		return;
	}
	// The same seed and preconditions: cooldowns, spawns and enemy choices repeat.
	model::GameRandom().SetSeed(Replay->GetSeed());
	if (IsPlayback() && !bTestRun)
	{
		const model::ReplayPreconditions& Recorded = Replay->GetPreconditions();
		Profiles.BeginOverride(Recorded.Difficulty, Recorded.Upgrades, Recorded.LevelIndex, Recorded.LevelDeaths);
		bOverridesProfile = true;
	}
}

void GameScene::AttachReplay()
{
	if (!Player)
	{
		return;
	}
	if (!Replay)
	{
		return;
	}
	if (IsPlayback())
	{
		Bot.Reset();
		Replay->BeginPlayback([this](const std::string&, const ECommandType InCommand)
			{
			if (Player && !Player->IsDestroying())
			{
				Player->Control(InCommand);
			} });
		GhostLayer = cocos2d::DrawNode::create();
		World->addChild(GhostLayer, view::cocos::GetZOrder(model::RenderLayer::Grade) - 1);
		ShowBanner(Text("REPLAY_TITLE"));
	}
	else
	{
		Player->SetControlListener([this](const ECommandType InCommand)
			{ Replay->Record(InCommand); });
	}
}

void GameScene::onEnter()
{
	Scene::onEnter();
	if (Replay)
	{
		GameContext::Get<model::SimulationClock>().SetTimeScale(1.0f);
		GameContext::Get<view::cocos::CocosClockDriver>().SetFrameOwner(this, [this](const float InDelta, const std::chrono::microseconds InBudget)
			{ RunFrame(InDelta, InBudget); });
	}
}

void GameScene::RunFrame(const float InDelta, const std::chrono::microseconds InBudget)
{
	if (InDelta <= 0.0f || bFinished)
	{
		GameContext::Get().Tick(InDelta * 1000.0f, InBudget);
		GameContext::Get<CommandsManager>().ForceSend();
		return;
	}
	if (!IsPlayback())
	{
		// Whole microseconds, so the recording holds exactly the time the game was given.
		const std::uint32_t Microseconds = static_cast<std::uint32_t>(std::max(1.0f, std::round(InDelta * 1000000.0f)));
		Replay->RecordFrame(Microseconds);
		AdvanceGame(static_cast<float>(Microseconds) * 0.000001f, InBudget);
		return;
	}
	// Playback runs recorded frames as their time comes due: slower than recorded repeats a picture, faster skips some.
	constexpr int MaxFramesPerPicture = 16;
	GameContext::Get<PlayerInputController>().SetLocked(true);
	PlaybackBacklog += InDelta;
	for (int Count = 0; Count < MaxFramesPerPicture && !bFinished; ++Count)
	{
		const model::ReplayFrame* const Frame = Replay->PeekFrame();
		if (!Frame)
		{
			// A recording that stops mid-level (left or crashed) ends here.
			if (!bTestRun)
			{
				Finish(bWon, 0.0f);
			}
			break;
		}
		const float Seconds = static_cast<float>(Frame->Microseconds) * 0.000001f;
		if (PlaybackBacklog < Seconds * 0.5f)
		{
			break;
		}
		PlaybackBacklog -= Seconds;
		model::Scheduler& Events = GameContext::Get<model::Scheduler>();
		TOptional<std::uint32_t> Limit;
		Limit.Set(Frame->DueEvents);
		Events.SetRunLimit(Limit);
		Replay->NextFrame();
		AdvanceGame(Seconds, InBudget);
		Events.SetRunLimit(TOptional<std::uint32_t>());
	}
	PlaybackBacklog = std::min(PlaybackBacklog, 0.25f);
}

void GameScene::AdvanceGame(const float InDelta, const std::chrono::microseconds InBudget)
{
	GameContext::Get().Tick(InDelta * 1000.0f, InBudget);
	if (IsPlayback())
	{
		Replay->SendCommands();
	}
	else
	{
		Replay->RecordDueEvents(GameContext::Get<model::Scheduler>().GetLastRunCount());
	}
	GameContext::Get<CommandsManager>().ForceSend();
	if (bFinished)
	{
		return;
	}
	Simulate(InDelta);
	if (Replay->IsCheckStep() && !bFinished)
	{
		Replay->Check(ComputeStateHash());
	}
}

void GameScene::UpdateSlowMotion(const float InWorldScale)
{
	GameContext::Get<model::SimulationClock>().SetTimeScale(InWorldScale);
	if (!SlowTint && InWorldScale < 1.0f)
	{
		SlowTint = cocos2d::LayerColor::create(cocos2d::Color4B(40, 80, 160, 55));
		addChild(SlowTint, ZHud - 1);
	}
	if (SlowTint)
	{
		SlowTint->setVisible(InWorldScale < 1.0f);
	}
}

void GameScene::StoreGhost()
{
	if (!Replay || IsPlayback() || Ghost.IsEmpty())
	{
		return;
	}
	const std::string& Key = Replay->GetPreconditions().Level;
	if (GGhosts.Level != Key)
	{
		GGhosts.Level = Key;
		GGhosts.Attempts.Clear();
	}
	if (GGhosts.Attempts.Size() >= MaxGhosts)
	{
		GGhosts.Attempts.Erase(GGhosts.Attempts.begin());
	}
	GGhosts.Attempts.PushBack(Ghost);
	Ghost = model::GhostTrack();
}

void GameScene::UpdateGhosts()
{
	if (!Replay)
	{
		return;
	}
	const float Now = static_cast<float>(Elapsed);
	if (!IsPlayback())
	{
		if (Player && !Player->IsDestroying())
		{
			Ghost.Add(Now, Player->GetPosition());
		}
		return;
	}
	if (!GhostLayer || GGhosts.Level != Replay->GetPreconditions().Level)
	{
		return;
	}
	// Every earlier attempt at once; the newer, the bluer.
	GhostLayer->clear();
	for (std::size_t Index = 0; Index < GGhosts.Attempts.Size(); ++Index)
	{
		if (const model::GhostSample* const Sample = GGhosts.Attempts[Index].Find(Now))
		{
			const float Share = static_cast<float>(Index + 1) / static_cast<float>(GGhosts.Attempts.Size());
			GhostLayer->drawSolidCircle(cocos2d::Vec2(Sample->Position.X, Sample->Position.Y), TileSize * 0.3f, 0.0f, 20, cocos2d::Color4F(1.0f - Share, 0.5f, Share, 0.35f));
		}
	}
}

void GameScene::WatchReplay(const std::filesystem::path& InPath)
{
	ReplayRequest Request;
	Request.Playback = ReplaySession::Load(InPath);
	if (!Request.Playback.Has())
	{
		return;
	}
	ReplaySession::SetRequest(std::move(Request));
	Restart();
}

std::uint64_t GameScene::ComputeStateHash() const
{
	model::StateHash Hash;
	for (const EObjectType Type : { EObjectType::Vehicle, EObjectType::Bullet, EObjectType::Wall, EObjectType::Pickup })
	{
		GameContext::Get<ObjectsFactory>().ForEachObject(Type, [&Hash](const FGameObjectHandle& InObject)
			{
			Hash.AddFloat(InObject->GetPosition().X);
			Hash.AddFloat(InObject->GetPosition().Y);
			Hash.Add(static_cast<std::uint64_t>(InObject->GetHealth())); });
	}
	Hash.Add(model::GameRandom().GetState());
	return Hash.Get();
}

int GameScene::CountPendingBake() const
{
	return (FloorMerge ? FloorMerge->CountPending() : 0) + (WallMerge ? WallMerge->CountPending() : 0);
}

int GameScene::BakeStep(const bool bInAllNow)
{
	for (TileMergeView* const View : { FloorMerge, WallMerge })
	{
		if (!View)
		{
			continue;
		}
		if (bInAllNow)
		{
			View->Flush();
		}
		else
		{
			View->Advance();
		}
	}
	return CountPendingBake();
}

void GameScene::onEnterTransitionDidFinish()
{
	TypedScene::onEnterTransitionDidFinish();
	// After the transition: the previous level's onExit (which restores the menu rate) has already run.
	ApplyFpsLimit(GameContext::Get<ProfileManager>().Get().FpsLimit);
}

void GameScene::onExit()
{
	if (Replay)
	{
		GameContext::Get<view::cocos::CocosClockDriver>().ClearFrameOwner(this);
		StoreGhost();
		Replay->Finish();
	}
	if (bOverridesProfile)
	{
		GameContext::Get<ProfileManager>().EndOverride();
		bOverridesProfile = false;
	}
	GameContext::Get<model::SimulationClock>().SetTimeScale(1.0f);
	if (bPaused)
	{
		cocos2d::Director::getInstance()->resume();
		bPaused = false;
		GameContext::Get<MusicManager>().SetPaused(false);
	}
	GameContext::Get<GroundManager>().Clear();
	if (!bTestRun)
	{
		// The debug speed of the pause menu does not outlive the level.
		cocos2d::Director::getInstance()->getScheduler()->setTimeScale(1.0f);
	}
	GameContext::Get<PlayerInputController>().SetLocked(false);
	ApplyMenuFrameRate();
	Scene::onExit();
}

bool GameScene::BuildStep()
{
	const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
	const int Rows = Level.GetRowCount();
	const int Columns = Level.GetColumnCount();
	const TArray<model::LevelObject>& Objects = Level.Layers.GetObjects();
	if (BuildIndex >= Rows * Columns)
	{
		const std::size_t ObjectIndex = static_cast<std::size_t>(BuildIndex - Rows * Columns);
		if (ObjectIndex >= Objects.Size())
		{
			return false;
		}
		const model::LevelObject& Object = Objects[ObjectIndex];
		const cocos2d::Vec2 Position((Object.Column + 0.5f) * TileSize, (Rows - Object.Row - 0.5f) * TileSize);
		SpawnObject(model::ResourceId(Object.Config), Position, 0);
		++BuildIndex;
		return true;
	}
	const int Row = BuildIndex / Columns;
	const int Column = BuildIndex % Columns;
	++BuildIndex;
	const float Y = (Rows - Row - 0.5f) * TileSize;
	const cocos2d::Vec2 Position((Column + 0.5f) * TileSize, Y);
	const char Tile = Level.Rows[Row][Column];
	const model::LegendEntry* const Entry = Legend.Find(Tile);
	if (!Entry)
	{
		return true;
	}
	const model::ResourceId Config(Entry->Config);
	switch (Entry->Role)
	{
	case model::TileRole::Wall:
	{
		GameObjectState* const Wall = SpawnWall(Config, Position);
		if (Wall && Entry->bIsBase)
		{
			Wall->SetOnKilledCallback([this](GameObjectState&)
				{
							LoseReasonKey = "RESULT_BASE_LOST";
							Finish(false, ResultDelayLose); });
		}
		break;
	}
	case model::TileRole::Pickup:
		SpawnCrate(Position, ConfigPath(Config));
		break;
	case model::TileRole::Crate:
		SpawnCrate(Position, "");
		break;
	case model::TileRole::Prop:
		GameContext::Get<ObjectsFactory>().CreateFromConfig(ConfigPath(Config), World, PositionOverride(Position));
		break;
	case model::TileRole::Player:
		PlayerSpawn = Position;
		break;
	case model::TileRole::Spawner:
		EnemySpawns[Tile].PushBack(Position);
		break;
	case model::TileRole::Empty:
		break;
	}
	return true;
}

bool GameScene::LoadStep()
{
	if (LoadPhase == LoadPhaseKind::Build)
	{
		if (BuildStep())
		{
			return true;
		}
		FinishInit();
		BakeTotal = std::max(1, CountPendingBake());
		LoadPhase = LoadPhaseKind::Bake;
		return true;
	}
	if (LoadPhase == LoadPhaseKind::Bake && BakeStep(false) > 0)
	{
		return true;
	}
	LoadPhase = LoadPhaseKind::Done;
	return false;
}

float GameScene::GetLoadProgress() const
{
	if (LoadPhase == LoadPhaseKind::Done)
	{
		return 1.0f;
	}
	if (LoadPhase == LoadPhaseKind::Bake)
	{
		return 0.5f + 0.5f * (1.0f - static_cast<float>(CountPendingBake()) / static_cast<float>(BakeTotal));
	}
	const int Total = std::max(1, Level.GetRowCount() * Level.GetColumnCount() + static_cast<int>(Level.Layers.GetObjects().Size()));
	return 0.5f * static_cast<float>(BuildIndex) / static_cast<float>(Total);
}

void GameScene::SpawnObject(const model::ResourceId& InConfig, const cocos2d::Vec2& InPosition, int /*InZOrder*/)
{
	GameContext::Get<ObjectsFactory>().CreateFromConfig(ConfigPath(InConfig), World, PositionOverride(InPosition));
}

GameObjectState* GameScene::SpawnWall(const model::ResourceId& InConfig, const cocos2d::Vec2& InPosition)
{
	const std::string_view Path = ConfigPath(InConfig);
	const model::IConfigNode& ConfigData = GameContext::Get<ConfigReader>().GetConfig(Path);
	model::JsonValue::Object Overrides = PositionOverride(InPosition);
	if (ConfigData.GetValueOr("tileset_frame", true))
	{
		Overrides.InsertOrAssign("texture_path", model::JsonValue(ResourceManifest::GetTilesetFrame(Tileset, ConfigData.GetValueOr("texture_path", ""))));
	}
	GameObjectState* const Created = GameContext::Get<ObjectsFactory>().CreateFromConfig(Path, World, Overrides).Get();
	Wall* const CreatedWall = ObjectCast<Wall>(Created);
	if (CreatedWall && CreatedWall->HasMergeMaterial() && WallMerge)
	{
		CreatedWall->SetMergeView(WallMerge);
	}
	return Created;
}

void GameScene::ApplyTuning()
{
	if (FloorMerge)
	{
		model::TileMergeSettings FlatTune = TuneSettings;
		FlatTune.SetRisePx(0.0f);
		FloorMerge->ApplySettings(FlatTune);
	}
	if (WallMerge)
	{
		WallMerge->ApplySettings(TuneSettings);
	}
}

void GameScene::BuildTileDebugPanel()
{
	if (TileDebugPanel)
	{
		TileDebugPanel->removeFromParent();
		TileDebugPanel = nullptr;
		return;
	}
	if (!WallMerge)
	{
		return;
	}
	struct Row
	{
		const char* Caption;
		float Min;
		float Max;
		float (*Get)(const model::TileMergeSettings&);
		void (*Set)(model::TileMergeSettings&, float);
	};
	static const Row Rows[]{
		{ "size", 0.6f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetSize(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetSize(V); } },
		{ "hard border", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetHardBorder(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetHardBorder(V); } },
		{ "plaster", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetPlaster(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetPlaster(V); } },
		{ "cracks", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetCracks(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetCracks(V); } },
		{ "wall corners", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetMaterial(model::MergeMaterial::Brick).CornerSharpness; }, [](model::TileMergeSettings& S, const float V)
			{
S.SetCornerSharpness(model::MergeMaterial::Brick, V); S.SetCornerSharpness(model::MergeMaterial::Stone, V); S.SetCornerSharpness(model::MergeMaterial::Wood, V); S.SetCornerSharpness(model::MergeMaterial::Road, V); } },
		{ "roundness", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetRoundness(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetRoundness(V); } },
		{ "floor hard border", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetFloorHardBorder(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetFloorHardBorder(V); } },
		{ "shadow opacity", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetShadowOpacity(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetShadowOpacity(V); } },
		{ "overlay", 0.0f, 0.6f, [](const model::TileMergeSettings& S)
			{ return S.GetOverlayAmount(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetOverlayAmount(V); } },
	};
	if (!bTuneReady)
	{
		TuneSettings = LoadTileMergeSettings();
		bTuneReady = true;
	}
	TileDebugPanel = WidgetFactory::Create(ids::widgets::TileMergeDebug);
	TileDebugPanel->SetText("title", "Tile merge (F5 closes)");
	const TArray<LayoutWidget*> Items = TileDebugPanel->SetListCount("rows", std::size(Rows));
	for (std::size_t Index = 0; Index < Items.Size(); ++Index)
	{
		const Row& Current = Rows[Index];
		LayoutWidget* const Item = Items[Index];
		Item->SetText("caption", Current.Caption);
		LayoutWidget* const Slider = Item->FindWidget("slider");
		const auto ShowValue = [Item](const float InValue)
		{
			Item->SetText("value", FormatTuneValue(InValue));
		};
		const float Start = Current.Get(TuneSettings);
		ShowValue(Start);
		Slider->SetSliderValue((Start - Current.Min) / (Current.Max - Current.Min));
		Slider->SetSliderHandler([this, Item, &Current](const float InFraction)
			{
					const float Value = Current.Min + InFraction * (Current.Max - Current.Min);
					Current.Set(TuneSettings, Value);
					Item->SetText("value", FormatTuneValue(Current.Get(TuneSettings)));
					ApplyTuning(); });
	}
	const cocos2d::Vec2 Origin = cocos2d::Director::getInstance()->getVisibleOrigin();
	const cocos2d::Size Visible = cocos2d::Director::getInstance()->getVisibleSize();
	TileDebugPanel->setPosition(Origin + cocos2d::Vec2(Visible.width * AiDebugPanelX + TileDebugPanel->getContentSize().width / 2, Visible.height * AiDebugPanelY - TileDebugPanel->getContentSize().height / 2));
	addChild(TileDebugPanel, ZHud + 2);
}

namespace
{
	constexpr float MaxChannel = 255.0f;
	constexpr float MaxClassScale = 2.0f;
	constexpr float IdleWaveDelay = 1.0e6f;
	constexpr float PanelGap = 8.0f;
	constexpr float PanelTop = 0.97f;
	constexpr GLubyte ActiveOpacity = 255;
	constexpr GLubyte InactiveOpacity = 110;
	constexpr std::string_view DepthLookConfigId = "cfg.depth_look";

	struct LightRow
	{
		const char* Caption;
		float Min;
		float Max;
		float (*Get)(const model::DepthLookSettings&);
		void (*Set)(model::DepthLookSettings&, float);
		std::optional<model::LightControl> Control;
	};

	const LightRow LightRows[]{
		{ "camera pitch", 20.0f, 90.0f, [](const model::DepthLookSettings& S)
			{ return S.GetCamera().GetPitchDeg(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetCamera().SetPitchDeg(V); }, std::nullopt },
		{ "light azimuth", 0.0f, 360.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetAzimuthDeg(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetAzimuthDeg(V); }, std::nullopt },
		{ "light elevation", model::SceneLight::MinElevationDeg, model::SceneLight::MaxElevationDeg, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetElevationDeg(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetElevationDeg(V); }, std::nullopt },
		{ "ambient", 0.0f, 1.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetAmbient().G / MaxChannel; },
			[](model::DepthLookSettings& S, const float V)
			{
				const auto Level = static_cast<std::uint8_t>(V * MaxChannel);
				S.GetLight().SetAmbient({ Level, Level, Level });
			},
			std::nullopt },
		{ "highlight", 0.0f, 1.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetHighlightStrength(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetHighlightStrength(V); }, model::LightControl::Highlight },
		{ "rim px", 0.0f, 8.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetRimPx(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetRimPx(V); }, model::LightControl::RimPx },
		{ "edge dark", 0.0f, 1.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetEdgeDark(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetEdgeDark(V); }, model::LightControl::DarkEdge },
		{ "bump", 0.0f, 8.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetBumpStrength(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetBumpStrength(V); }, model::LightControl::Bump },
		{ "shadow opacity", 0.0f, 1.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetShadowOpacity(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetShadowOpacity(V); }, std::nullopt },
	};

	struct ScaleRow
	{
		const char* Caption;
		float model::LightFeatures::*Member;
		model::LightControl Control;
	};

	const ScaleRow ScaleRows[]{
		{ "highlight x", &model::LightFeatures::HighlightScale, model::LightControl::Highlight },
		{ "dark edge x", &model::LightFeatures::DarkEdgeScale, model::LightControl::DarkEdge },
		{ "bump x", &model::LightFeatures::BumpScale, model::LightControl::Bump },
	};

	constexpr model::LightControl FeatureControls[]{
		model::LightControl::Highlight, model::LightControl::DarkEdge, model::LightControl::Bump,
		model::LightControl::NormalMap, model::LightControl::Flashes, model::LightControl::TileNormals
	};
	static_assert(std::size(FeatureControls) == model::LightFeatureRows.size(), "one control per feature row");
}

cocos2d::Scene* GameScene::CreateLightEditorScene(const int InSpawnIndex)
{
	model::LightEditorSpawns Spawns;
	Spawns.Load(config_refs::GetConfig(ids::configs::LightEditor));
	if (Spawns.GetCount() == 0)
	{
		return nullptr;
	}
	const int Index = std::clamp(InSpawnIndex, 0, Spawns.GetCount() - 1);
	const model::LightEditorMap Map = Spawns.BuildMap(Index);
	LevelData Data;
	Data.Name = Spawns.Get(Index).Caption;
	Data.Tileset = Spawns.GetTileset();
	Data.Rows = Map.Rows;
	Data.Ground = Map.Ground;
	Data.TotalEnemies = 1;
	Data.MaxAlive = 1;
	Wave Idle;
	Idle.Delay = IdleWaveDelay;
	Idle.MaxAlive = 1;
	Idle.Entries.PushBack({ tiles::EnemySpawn, 1 });
	Data.Waves.PushBack(Idle);
	GameScene* const NewScene = create(CustomLevel, Origin::Menu, &Data, false);
	if (!NewScene)
	{
		return nullptr;
	}
	NewScene->bLightEditor = true;
	NewScene->LightSpawns = Spawns;
	NewScene->LightSpawnIndex = Index;
	NewScene->SetFitMap(true);
	NewScene->BuildLightPanels();
	return NewScene;
}

void GameScene::BuildLightDebugPanel()
{
	if (bLightEditor)
	{
		return;
	}
	if (LightDebugPanel)
	{
		RemoveLightPanels();
		return;
	}
	BuildLightPanels();
}

void GameScene::RemoveLightPanels()
{
	for (LayoutWidget** const Panel : { &LightDebugPanel, &LightClassPanel, &LightSpawnPanel })
	{
		if (*Panel)
		{
			(*Panel)->removeFromParent();
			*Panel = nullptr;
		}
	}
	LightRowItems.Clear();
	LightScaleItems.Clear();
	LightClassItems.Clear();
	LightFeatureItems.Clear();
}

void GameScene::ApplyLightEdit()
{
	if (!bTuneReady)
	{
		TuneSettings = LoadTileMergeSettings();
		bTuneReady = true;
	}
	GameContext::Get<DepthLook>().GetSettings().ApplyToWalls(TuneSettings);
	ApplyTuning();
	RefreshLightControls();
}

void GameScene::BuildLightPanels()
{
	LightDebugPanel = WidgetFactory::Create(ids::widgets::LightDebug);
	LightDebugPanel->SetText("title", bLightEditor ? "Light editor" : "Lighting (F6 closes)");
	LightDebugPanel->SetText("scales_title", "Class scale");
	LightRowItems = LightDebugPanel->SetListCount("rows", std::size(LightRows));
	for (std::size_t Index = 0; Index < LightRowItems.Size(); ++Index)
	{
		const LightRow& Current = LightRows[Index];
		LayoutWidget* const Item = LightRowItems[Index];
		Item->SetText("caption", Current.Caption);
		Item->FindWidget("slider")->SetSliderHandler([this, &Current](const float InFraction)
			{
					Current.Set(GameContext::Get<DepthLook>().EditSettings(), Current.Min + InFraction * (Current.Max - Current.Min));
					ApplyLightEdit(); });
	}
	LightScaleItems = LightDebugPanel->SetListCount("scales", std::size(ScaleRows));
	for (std::size_t Index = 0; Index < LightScaleItems.Size(); ++Index)
	{
		const ScaleRow& Current = ScaleRows[Index];
		LightScaleItems[Index]->SetText("caption", Current.Caption);
		LightScaleItems[Index]->FindWidget("slider")->SetSliderHandler([this, &Current](const float InFraction)
			{
					GameContext::Get<DepthLook>().EditSettings().EditClassFeatures(LightEditClass).*Current.Member = InFraction * MaxClassScale;
					ApplyLightEdit(); });
	}

	LightClassPanel = WidgetFactory::Create(ids::widgets::LightClasses);
	LightClassPanel->SetText("classes_title", "Object class");
	LightClassPanel->SetText("features_title", "Light terms");
	LightClassItems = LightClassPanel->SetListCount("classes", model::LitClassCount);
	for (int ClassIndex = 0; ClassIndex < model::LitClassCount; ++ClassIndex)
	{
		LightClassItems[ClassIndex]->SetClickHandler([this, ClassIndex]()
			{
					LightEditClass = static_cast<model::LitClass>(ClassIndex);
					RefreshLightControls(); });
	}
	LightFeatureItems = LightClassPanel->SetListCount("features", model::LightFeatureRows.size());
	for (std::size_t FeatureIndex = 0; FeatureIndex < model::LightFeatureRows.size(); ++FeatureIndex)
	{
		LightFeatureItems[FeatureIndex]->SetClickHandler([this, FeatureIndex]()
			{
					model::LightFeatures& Features = GameContext::Get<DepthLook>().EditSettings().EditClassFeatures(LightEditClass);
					const model::LightFeatureRow& Row = model::LightFeatureRows[FeatureIndex];
					model::SetLightFeature(Features, Row, !model::GetLightFeature(Features, Row));
					ApplyLightEdit(); });
	}
	RefreshLightControls();

	const cocos2d::Vec2 Origin = cocos2d::Director::getInstance()->getVisibleOrigin();
	const cocos2d::Size Visible = cocos2d::Director::getInstance()->getVisibleSize();
	const float Top = Origin.y + Visible.height * (bLightEditor ? PanelTop : AiDebugPanelY);
	float Left = Origin.x + Visible.width * AiDebugPanelX;
	if (bLightEditor)
	{
		BuildLightSpawnerPanel();
		LightSpawnPanel->setPosition(Left + LightSpawnPanel->getContentSize().width / 2, Top - LightSpawnPanel->getContentSize().height / 2);
		addChild(LightSpawnPanel, ZHud + 2);
		Left += LightSpawnPanel->getContentSize().width + PanelGap;
	}
	LightDebugPanel->setPosition(Left + LightDebugPanel->getContentSize().width / 2, Top - LightDebugPanel->getContentSize().height / 2);
	addChild(LightDebugPanel, ZHud + 2);
	Left += LightDebugPanel->getContentSize().width + PanelGap;
	LightClassPanel->setPosition(Left + LightClassPanel->getContentSize().width / 2, Top - LightClassPanel->getContentSize().height / 2);
	addChild(LightClassPanel, ZHud + 2);
}

void GameScene::BuildLightSpawnerPanel()
{
	LightSpawnPanel = WidgetFactory::Create(ids::widgets::LightSpawner);
	LightSpawnPanel->SetText("title", "Spawn in the middle");
	const TArray<LayoutWidget*> Buttons = LightSpawnPanel->SetListCount("spawns", static_cast<std::size_t>(LightSpawns.GetCount()));
	for (int Index = 0; Index < LightSpawns.GetCount(); ++Index)
	{
		const bool bSelected = Index == LightSpawnIndex;
		Buttons[static_cast<std::size_t>(Index)]->SetText("text", std::string(bSelected ? "> " : "  ") + LightSpawns.Get(Index).Caption);
		Buttons[static_cast<std::size_t>(Index)]->SetClickHandler([Index]()
			{
					GameContext::Get<DepthLook>().PinTuning();
					SwitchScene(GameScene::CreateLightEditorScene(Index)); });
	}
	const TArray<LayoutWidget*> Actions = LightSpawnPanel->SetListCount("actions", 2);
	Actions[0]->SetText("text", "Save to config");
	Actions[0]->SetClickHandler([this, Button = Actions[0]]()
		{ SaveLightClasses(Button); });
	Actions[1]->SetText("text", "Back");
	Actions[1]->SetClickHandler([]()
		{
				GameContext::Get<DepthLook>().ClearPinnedTuning();
				SwitchScene(MenuScene::CreateScene()); });
}

void GameScene::SaveLightClasses(LayoutWidget* const InButton)
{
	const std::string Root = GameContext::Get<UiStyle>().GetEditor().DevResourcesRoot;
	std::string Path;
	for (const config_refs::GroupEntry& Entry : config_refs::ListGroupEntries(DepthLookConfigId))
	{
		if (Entry.Id == DepthLookConfigId)
		{
			Path = Entry.Path;
		}
	}
	bool bSaved = false;
	if (bHasDebugTools && !Root.empty() && !Path.empty() && std::filesystem::is_directory(Root))
	{
		const std::string File = model::JoinSourcePath(Root, Path);
		std::ifstream In(File, std::ios::binary);
		std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		In.close();
		std::array<model::LightFeatures, model::LitClassCount> Classes;
		for (int ClassIndex = 0; ClassIndex < model::LitClassCount; ++ClassIndex)
		{
			Classes[static_cast<std::size_t>(ClassIndex)] = GameContext::Get<DepthLook>().GetSettings().GetClassFeatures(static_cast<model::LitClass>(ClassIndex));
		}
		if (model::LitClassesWriter::Replace(Text, model::LitClassesWriter::Format(Classes)))
		{
			std::ofstream Out(File, std::ios::binary | std::ios::trunc);
			Out << Text;
			bSaved = Out.good();
		}
	}
	InButton->SetText("text", bSaved ? "Saved" : "Not saved (no source folder)");
}

void GameScene::RefreshLightControls()
{
	for (int ClassIndex = 0; ClassIndex < model::LitClassCount; ++ClassIndex)
	{
		const bool bSelected = ClassIndex == static_cast<int>(LightEditClass);
		LightClassItems[ClassIndex]->SetText("text", std::string(bSelected ? "> " : "  ") + model::GetLitClassCaption(static_cast<model::LitClass>(ClassIndex)));
	}
	const model::DepthLookSettings& Settings = GameContext::Get<DepthLook>().GetSettings();
	const model::LightFeatures& Features = Settings.GetClassFeatures(LightEditClass);
	const model::LightFeatures Allowed = Settings.GetFeatures(LightEditClass);
	for (std::size_t FeatureIndex = 0; FeatureIndex < model::LightFeatureRows.size(); ++FeatureIndex)
	{
		const model::LightFeatureRow& Row = model::LightFeatureRows[FeatureIndex];
		LightFeatureItems[FeatureIndex]->SetText("text", std::string(Row.Caption) + ": " + (model::GetLightFeature(Features, Row) ? "on" : "off"));
		LightFeatureItems[FeatureIndex]->setCascadeOpacityEnabled(true);
		LightFeatureItems[FeatureIndex]->setOpacity(model::IsLightControlActive(Allowed, LightEditClass, FeatureControls[FeatureIndex]) ? ActiveOpacity : InactiveOpacity);
	}
	for (std::size_t Index = 0; Index < LightRowItems.Size(); ++Index)
	{
		const LightRow& Current = LightRows[Index];
		const float Value = Current.Get(Settings);
		LightRowItems[Index]->SetText("value", FormatTuneValue(Value));
		LightRowItems[Index]->FindWidget("slider")->SetSliderValue((Value - Current.Min) / (Current.Max - Current.Min));
		LightRowItems[Index]->SetEnabled(!Current.Control || model::IsLightControlActive(Allowed, LightEditClass, *Current.Control));
	}
	for (std::size_t Index = 0; Index < LightScaleItems.Size(); ++Index)
	{
		const ScaleRow& Current = ScaleRows[Index];
		LightScaleItems[Index]->SetText("value", FormatTuneValue(Features.*Current.Member));
		LightScaleItems[Index]->FindWidget("slider")->SetSliderValue(Features.*Current.Member / MaxClassScale);
		LightScaleItems[Index]->SetEnabled(model::IsLightControlActive(Allowed, LightEditClass, Current.Control));
	}
}

model::TileMergeSettings GameScene::LoadTileMergeSettings() const
{
	model::TileMergeSettings Settings;
	if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::TileMerge, "tile_merge"))
	{
		Settings.Load(*Node, Tileset);
		PlayerProfile& Profile = GameContext::Get<ProfileManager>().Get();
		if (Profile.GraphicsQualityLevel < 0)
		{
			Profile.GraphicsQualityLevel = static_cast<int>(model::PickGraphicsQuality(MeasureGraphics(Settings), Settings.GetPickBudgetMs()));
			GameContext::Get<ProfileManager>().Save();
		}
		Settings.ApplyQuality(*Node, static_cast<model::GraphicsQuality>(std::clamp(Profile.GraphicsQualityLevel, 0, model::GraphicsQualityCount - 1)));
	}
	GameContext::Get<DepthLook>().GetSettings().ApplyToWalls(Settings);
	const ArtStyleDef& Style = GetArtStyleDef(GameContext::Get<ProfileManager>().Get().ArtStyle);
	if (!Style.bWallMerge)
	{
		Settings.SetEnabled(false);
	}
	if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::TileMerge, "tile_merge"); Node && !Style.bSmooth)
	{
		Settings.ApplyPixelArt(*Node);
	}
	if (!Style.bShadows)
	{
		Settings.SetShadowOpacity(0.0f);
	}
	if (!Style.bWallSides)
	{
		Settings.SetSidesAllowed(false);
	}
	if (!Style.bWallRise)
	{
		Settings.SetRiseAllowed(false);
	}
	return Settings;
}

void GameScene::RefreshGraphicsQuality()
{
	const int Wanted = GameContext::Get<ProfileManager>().Get().GraphicsQualityLevel;
	if (Wanted == AppliedQuality || !WallMerge)
	{
		return;
	}
	AppliedQuality = Wanted;
	const model::TileMergeSettings Settings = LoadTileMergeSettings();
	if (!Settings.IsEnabled())
	{
		return;
	}
	TuneSettings = Settings;
	for (TileMergeView* const View : { FloorMerge, WallMerge })
	{
		if (View)
		{
			View->Reconfigure(Settings);
		}
	}
}

TArray<std::uint8_t> GameScene::BuildGroundMask(const model::MergeMaterial InMaterial) const
{
	const int Columns = Level.GetColumnCount();
	const int Rows = Level.GetRowCount();
	const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
	TArray<std::uint8_t> Forest;
	Forest.Resize(static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows), 0);
	for (int Row = 0; Row < Rows && Row < static_cast<int>(Level.Ground.Size()); ++Row)
	{
		for (int Column = 0; Column < Columns && Column < static_cast<int>(Level.Ground[Row].size()); ++Column)
		{
			const model::GroundEntry* const Entry = Legend.FindGround(Level.Ground[Row][Column]);
			model::MergeMaterial Material = model::MergeMaterial::Water;
			if (Entry && model::TileMergeSettings::FindMaterial(Entry->Merge, Material) && Material == InMaterial)
			{
				Forest[static_cast<std::size_t>(Row) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(Column)] = 1;
			}
		}
	}
	return Forest;
}

void GameScene::AddForestSprites(const model::TileMergeSettings& InSettings, cocos2d::Node* const InParent, const unsigned InSeed) const
{
	const int Columns = Level.GetColumnCount();
	const int Rows = Level.GetRowCount();
	const TArray<std::uint8_t> Forest = BuildGroundMask(model::MergeMaterial::Forest);
	TArray<std::uint8_t> Blocked;
	Blocked.Resize(Forest.Size(), 0);
	for (int Row = 0; Row < Rows && Row < static_cast<int>(Level.Rows.Size()); ++Row)
	{
		for (int Column = 0; Column < Columns && Column < static_cast<int>(Level.Rows[Row].size()); ++Column)
		{
			Blocked[static_cast<std::size_t>(Row) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(Column)] = Level.Rows[Row][Column] != '.' ? 1 : 0;
		}
	}
	if (cocos2d::Node* const Trees = ForestSpriteLayer::Create(InSettings, Columns, Rows, Forest, Blocked, InSeed + ForestSpriteSeedShift))
	{
		InParent->addChild(Trees);
	}
}

TArray<std::uint8_t> GameScene::BuildWallMask() const
{
	const int Columns = Level.GetColumnCount();
	const int Rows = Level.GetRowCount();
	const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
	TArray<std::uint8_t> Walls;
	Walls.Resize(static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows), 0);
	for (int Row = 0; Row < Rows && Row < static_cast<int>(Level.Rows.Size()); ++Row)
	{
		for (int Column = 0; Column < Columns && Column < static_cast<int>(Level.Rows[Row].size()); ++Column)
		{
			const model::LegendEntry* const Entry = Legend.Find(Level.Rows[Row][Column]);
			Walls[static_cast<std::size_t>(Row) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(Column)] = Entry && Entry->Role == model::TileRole::Wall ? 1 : 0;
		}
	}
	return Walls;
}

TileMergeView* GameScene::CreateFloorMerge(const model::TileMergeSettings& InSettings, const unsigned InSeed) const
{
	// the floor lies flat: nothing of it stands up
	model::TileMergeSettings Flat = InSettings;
	Flat.SetRisePx(0.0f);
	TileMergeView* const View = TileMergeView::Create(Flat, Level.GetColumnCount(), Level.GetRowCount(), InSeed + FloorSeedShift, 1);
	const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
	for (int Row = 0; Row < Level.GetRowCount() && Row < static_cast<int>(Level.Ground.Size()); ++Row)
	{
		for (int Column = 0; Column < Level.GetColumnCount() && Column < static_cast<int>(Level.Ground[Row].size()); ++Column)
		{
			const model::GroundEntry* const Entry = Legend.FindGround(Level.Ground[Row][Column]);
			model::MergeMaterial Material = model::MergeMaterial::Water;
			if (Entry && model::TileMergeSettings::FindMaterial(Entry->Merge, Material))
			{
				View->SetCell(Column, Row, Material, 1.0f);
			}
		}
	}
	return View;
}

namespace
{
	model::DeathPenalty LoadDeathPenalty()
	{
		model::DeathPenalty Penalty;
		if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::DeathPenalty, "death_penalty"))
		{
			Penalty.Load(*Node);
		}
		return Penalty;
	}

	int ScaleCoins(const int InCoins)
	{
		return static_cast<int>(std::lround(InCoins * CurrentDifficulty().Coins));
	}

	int GetLevelDeaths(const int InLevel)
	{
		if (!CurrentDifficulty().bDeathPenalty)
		{
			return 0;
		}
		const auto& Deaths = GameContext::Get<ProfileManager>().Get().LevelDeaths;
		auto* const Found = Deaths.Find(InLevel);
		return Found ? *Found : 0;
	}
}

void GameScene::SpawnPlayer(const cocos2d::Vec2& InPosition)
{
	auto NewPlayer = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(ConfigPath(ids::configs::PlayerTank), World, PositionOverride(InPosition));
	if (!NewPlayer)
	{
		model::Log::Error("GameScene: could not create the player tank");
		return;
	}

	NewPlayer->SetBounds(view::cocos::FromCocos(Playfield));
	GameContext::Get<UpgradeManager>().ApplyTo(*NewPlayer);
	if (!IsCustom())
	{
		const int Deaths = GetLevelDeaths(LevelIndex);
		const model::DeathPenalty Penalty = LoadDeathPenalty();
		NewPlayer->SetHealth(static_cast<int>(std::ceil(NewPlayer->GetMaxHealth() * Penalty.GetHealthShare(Deaths))));
		if (!NewPlayer->HasUnlimitedAmmo())
		{
			NewPlayer->SetAmmo(static_cast<int>(std::ceil(NewPlayer->GetMaxAmmo() * Penalty.GetAmmoShare(Deaths))));
		}
	}
	PlayerHealth = NewPlayer->GetHealth();
	NewPlayer->SetOnKilledCallback([this](GameObjectState&)
		{
				Player = nullptr;
				OnPlayerKilled(); });
	Player = NewPlayer.Get();
}

void GameScene::ShowBanner(const std::string& InText)
{
	const viewmodel::HudLayout& HudStyle = GameContext::Get<UiStyle>().GetHud();
	auto BannerLabel = widgets::CreateLabel(InText, HudStyle.BannerFontSize, widgets::colors::Accent(), true);
	BannerLabel->setPosition(Playfield.getMidX(), BottomHudHeight + Playfield.getMidY() + TileSize * 2);
	BannerLabel->setOpacity(0);
	addChild(BannerLabel, ZOverlay - 1);
	BannerLabel->runAction(cocos2d::Sequence::create(
		cocos2d::FadeIn::create(HudStyle.BannerFadeIn), cocos2d::DelayTime::create(HudStyle.BannerHold), cocos2d::FadeOut::create(HudStyle.BannerFadeOut), cocos2d::RemoveSelf::create(), nullptr));
}

void GameScene::update(const float InDelta)
{
	// A frame with no time passing (the test runner steps by hand and leaves the engine's own frames at time scale 0) must not run the game: enemy rolls would draw random numbers per drawn frame and make runs differ.
	// A recorded or replayed level is stepped by the clock driver instead.
	if (bFinished || InDelta <= 0.0f || Replay)
	{
		return;
	}
	Simulate(InDelta);
}

void GameScene::UpdateBot(const float InDelta)
{
	if (!Bot)
	{
		return;
	}
	// A level script that locks the player's input locks the bot too: it must not drive during a cutscene.
	if (GameContext::Get<PlayerInputController>().IsLocked())
	{
		Bot->Halt();
	}
	else
	{
		Bot->Update(InDelta);
	}
}

void GameScene::Simulate(const float InDelta)
{
	Elapsed += InDelta;
	RefreshGraphicsQuality();
	GameContext::Get<PhysicsManager>().BeginFrame();
	// While recording, the bot decides before the tanks move: that is when a playback sends the same commands.
	if (Replay)
	{
		UpdateBot(InDelta);
	}
	const float WorldScale = GameContext::Get<ObjectsFactory>().GetWorldTimeScale();
	UpdateSlowMotion(WorldScale);
	const float WorldDelta = InDelta * WorldScale;
	GameContext::Get<ObjectsFactory>().UpdateAll(InDelta);
	UpdateCamera(InDelta);
	if (Player)
	{
		bPlayerHurt = bPlayerHurt || Player->GetHealth() < PlayerHealth;
		PlayerHealth = Player->GetHealth();
	}
	if (!Replay)
	{
		UpdateBot(InDelta);
	}
	if (Spawner)
	{
		Spawner->Update(WorldDelta);
		if (Spawner->IsDone())
		{
			Finish(true, ResultDelayWin);
		}
	}
	if (Script)
	{
		Script->Update(WorldDelta);
	}
	UpdateDroneBays(WorldDelta);
	UpdateAiDebug();
	UpdateGhosts();
	BattleLights.Update(WorldScale);
}

void GameScene::UpdateCamera(const float InDelta)
{
	if (Player && Player->GetVisual())
	{
		const cocos2d::Vec2 Position = view::cocos::ToCocos(Player->GetPosition());
		CameraFocus = { Position.x, Position.y };
	}
	// The view is the playfield widened to the window's visible width, so a wide window shows map, not empty margins.
	const model::RectF Visible = GetScreenLayout().GetVisibleRect();
	const model::Vec2f MapSize = { Playfield.size.width, Playfield.size.height };
	// A map bigger than the screen is seen through a screen-sized view, so the camera scrolls and follows the player.
	const model::Vec2f ViewSize = model::MapCamera::ComputeViewSize(MapSize, { DesignWidth, GridRows * TileSize }, Visible.Size.X);
	const float ViewLeft = std::min(Visible.Origin.X, 0.0f);
	float Scale = bFitMap ? model::MapCamera::ComputeFitScale(MapSize, ViewSize)
						  : model::MapCamera::ComputeScale(GameContext::Get<ProfileManager>().Get().MapScale, MapSize, ViewSize);
	if (Script)
	{
		model::ScriptCamera& ScriptView = Script->GetCamera();
		ScriptView.Update(InDelta, CameraFocus);
		CameraFocus = ScriptView.GetFocus();
		Scale *= ScriptView.GetZoom();
	}
	const model::Vec2f Offset = model::MapCamera::ComputeOffset(CameraFocus, Scale, MapSize, ViewSize);
	PlayClip->setClippingRegion(cocos2d::Rect(ViewLeft, 0.0f, ViewSize.X, ViewSize.Y));
	PlayArea->setScale(Scale);
	const model::Vec2f Shaken = UpdateShake(InDelta);
	PlayArea->setPosition(ViewLeft + Offset.X + Shaken.X, Offset.Y + Shaken.Y);
	PlayClip->setClippingEnabled(true);
	CullObjects(model::MapCamera::ComputeWorldView(Offset, Scale, ViewSize));
}

model::Vec2f GameScene::UpdateShake(const float InDelta)
{
	static constexpr std::pair<const char*, const char*> Sources[] = { { "player.hit", "player_hit" }, { "enemy.destroyed", "enemy_destroyed" }, { "wall.destroyed", "wall_destroyed" } };
	const model::IConfigNode* const Node = config_refs::GetConfig(ids::configs::TankLook).FindChild("shake");
	Shake.Update(InDelta);
	const model::GameEvents& Events = GameContext::Get<model::GameEvents>();
	for (std::size_t Index = 0; Index < std::size(Sources); ++Index)
	{
		const int Count = Events.GetCount(Sources[Index].first);
		if (Count > ShakeSeen[Index])
		{
			Shake.Add(Node ? Node->GetValueOr(Sources[Index].second, 0.0f) : 0.0f);
		}
		ShakeSeen[Index] = Count;
	}
	return Shake.GetOffset();
}

void GameScene::CullObjects(const model::RectF& InView)
{
	// A margin keeps shadows, bullets and effects that reach into the view from being cut off.
	const float Margin = TileSize * CullMarginTiles;
	const model::RectF View(InView.Origin.X - Margin, InView.Origin.Y - Margin, InView.Size.X + Margin * 2.0f, InView.Size.Y + Margin * 2.0f);
	GameContext::Get<ObjectsFactory>().ForEachObject(EObjectType::Undefined, [&View](const FGameObjectHandle& InObject)
		{
		if (!InObject || InObject->IsDestroying() || !InObject->GetVisual())
		{
			return;
		}
		const model::Vec2f Position = InObject->GetPosition();
		const model::Vec2f Half = InObject->GetVisualSize() * InObject->GetVisualScale().X * 0.5f;
		const bool bSeen = Position.X + Half.X >= View.Origin.X && Position.X - Half.X <= View.Origin.X + View.Size.X
			&& Position.Y + Half.Y >= View.Origin.Y && Position.Y - Half.Y <= View.Origin.Y + View.Size.Y;
		InObject->SetCulled(!bSeen); });
}

void GameScene::UpdateAiDebug()
{
	if (!AiDebugLayer)
	{
		return;
	}
	size_t Used = 0;
	std::string Panel;
	if (bShowAiDebug)
	{
		GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([this, &Used, &Panel](Vehicle& InTank)
			{
					if (InTank.IsDestroying() || !InTank.GetAi() || !InTank.GetVisual())
					{
						return;
					}
					if (Used == AiDebugLabels.Size())
					{
						cocos2d::Label* const NewLabel = widgets::CreateLabel("", AiDebugFontSize, widgets::colors::Accent(), false);
						AiDebugLayer->addChild(NewLabel);
						AiDebugLabels.PushBack(NewLabel);
					}
					cocos2d::Label* const CurrentLabel = AiDebugLabels[Used++];
					const std::string Tag = "#" + std::to_string(Used) + " " + std::string(model::GetTacticName(InTank.GetAi()->GetTactic()))
						+ "\nhp " + std::to_string(InTank.GetHealth()) + "/" + std::to_string(InTank.GetMaxHealth());
					CurrentLabel->setString(Tag);
					Panel += Tag + "  " + std::string(InTank.GetName().View()) + "  hp " + std::to_string(InTank.GetHealth()) + "/" + std::to_string(InTank.GetMaxHealth())
						+ "  arm " + std::to_string(InTank.GetArmor()) + "  dmg " + std::to_string(InTank.GetDamage())
						+ "  spd " + std::to_string(static_cast<int>(InTank.GetSpeed())) + "  phase " + std::to_string(InTank.GetPhase())
						+ (InTank.GetReloadRemaining() > 0.0f ? "  reload" : "");
					for (const BuffSet::Active& CurrentBuff : InTank.GetBuffs().GetActive())
					{
						Panel += "  +" + std::string(CurrentBuff.Def.Id.View());
					}
					for (size_t Index = 0; Index < InTank.GetAbilityCount(); ++Index)
					{
						const Ability* const CurrentAbility = InTank.GetAbility(Index);
						if (CurrentAbility && CurrentAbility->GetCooldownRemaining() > 0.0f)
						{
							Panel += "  cd" + std::to_string(Index) + " " + std::to_string(static_cast<int>(std::ceil(CurrentAbility->GetCooldownRemaining()))) + "s";
						}
					}
					Panel += "\n";
					CurrentLabel->setPosition(view::cocos::ToCocos(InTank.GetPosition()) + cocos2d::Vec2(0.0f, TileSize * 0.75f));
					CurrentLabel->setVisible(true); });
	}
	for (size_t Index = Used; Index < AiDebugLabels.Size(); ++Index)
	{
		AiDebugLabels[Index]->setVisible(false);
	}
	std::string BotText;
	DrawBotDebug(BotText);
	AiDebugPanel->setString(Panel);
	AiDebugPanel->setVisible(bShowAiDebug);
	AiBotPanel->setString(BotText);
	AiBotPanel->setVisible(bShowAiDebug && !BotText.empty());
	AiPanelBackground->clear();
	if (bShowAiDebug)
	{
		for (const cocos2d::Label* const Panel : { AiDebugPanel, AiBotPanel })
		{
			if (Panel->isVisible())
			{
				const cocos2d::Vec2 Corner = Panel->getPosition();
				const cocos2d::Size Size = Panel->getContentSize();
				AiPanelBackground->drawSolidRect(cocos2d::Vec2(Corner.x - 4.0f, Corner.y - Size.height - 4.0f), cocos2d::Vec2(Corner.x + Size.width + 4.0f, Corner.y + 4.0f), cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.6f));
			}
		}
	}
}

void GameScene::DrawBotDebug(std::string& InOutPanel)
{
	AiDebugDraw->clear();
	if (Bot)
	{
		Bot->SetDebug(bShowAiDebug);
	}
	if (!bShowAiDebug || !Bot || !Player || !Player->GetVisual())
	{
		return;
	}
	const PlayerBot::DebugInfo& Info = Bot->GetDebug();
	const auto CellCorner = [](const model::GridCell& InCell)
	{
		return cocos2d::Vec2(InCell.X * TileSize, InCell.Y * TileSize);
	};
	// What the path finder thinks is a wall: red = stone, orange = breakable.
	for (const auto& Entry : Info.Cells)
	{
		const cocos2d::Vec2 Corner = CellCorner(Entry.first);
		const cocos2d::Color4F Fill = Entry.second == model::CellPass::Blocked ? cocos2d::Color4F(1.0f, 0.1f, 0.1f, 0.25f) : cocos2d::Color4F(1.0f, 0.6f, 0.1f, 0.2f);
		AiDebugDraw->drawSolidRect(Corner, Corner + cocos2d::Vec2(TileSize, TileSize), Fill);
	}
	// What the physics sees: the solid cells of the walls around the player.
	const cocos2d::Vec2 Here = view::cocos::ToCocos(Player->GetPosition());
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&](Wall& InWall)
		{
		if (!InWall.GetVisual() || InWall.IsDestroying() || view::cocos::ToCocos(InWall.GetPosition()).distance(Here) > TileSize * 3.5f)
		{
			return;
		}
		const model::CellGrid& Mask = InWall.GetMask();
		const model::RectF Box = InWall.GetCollisionRect();
		const float Cell = InWall.GetCellSize();
		for (int Row = 0; Row < Mask.GetCellsPerSide(); ++Row)
		{
			for (int Column = 0; Column < Mask.GetCellsPerSide(); ++Column)
			{
				if (Mask.IsSolid(Column, Row))
				{
					const cocos2d::Vec2 Low(Box.Origin.X + Column * Cell, Box.Origin.Y + Row * Cell);
					AiDebugDraw->drawRect(Low, Low + cocos2d::Vec2(Cell, Cell), cocos2d::Color4F(0.2f, 0.9f, 1.0f, 0.8f));
				}
			}
		} });
	// The path the bot follows to its target.
	cocos2d::Vec2 Previous = Here;
	for (const model::GridCell& Step : Info.Path)
	{
		const cocos2d::Vec2 Centre = CellCorner(Step) + cocos2d::Vec2(TileSize * 0.5f, TileSize * 0.5f);
		AiDebugDraw->drawLine(Previous, Centre, cocos2d::Color4F(1.0f, 0.9f, 0.1f, 1.0f));
		AiDebugDraw->drawDot(Centre, 4.0f, cocos2d::Color4F(1.0f, 0.9f, 0.1f, 1.0f));
		Previous = Centre;
	}
	if (!Info.Path.IsEmpty())
	{
		AiDebugDraw->drawDot(cocos2d::Vec2(Info.Target.X, Info.Target.Y), 6.0f, cocos2d::Color4F(0.2f, 1.0f, 0.2f, 1.0f));
	}
	InOutPanel += "\nAUTO AI: " + Info.Summary + "\n";
	for (const std::string& Line : Info.Log)
	{
		InOutPanel += Line + "\n";
	}
}

void GameScene::OnEnemyKilled(GameObjectState& InEnemy, const bool bInCountsForWin)
{
	if (bFinished)
	{
		return;
	}

	const bool bPlayerKill = InEnemy.GetLastDamageSource() != ETeam::Enemy;
	if (bInCountsForWin && bPlayerKill)
	{
		++Session.Defeated;
		if (Session.TotalEnemies > 0 && Session.Defeated >= GameContext::Get<MusicManager>().GetIntenseProgress() * Session.TotalEnemies)
		{
			GameContext::Get<MusicManager>().Request(model::MusicMood::Intense);
		}
	}
	else if (bInCountsForWin && Spawner)
	{
		Spawner->SendReplacement();
	}
	auto CurrentTank = ObjectCast<Vehicle>(&InEnemy);
	events::Report("enemy.destroyed");
	if (bPlayerKill)
	{
		events::Report("enemy.killed");
		++Session.Kills;
		Session.Score += CurrentTank ? CurrentTank->GetScoreReward() : KillScore;
		if (!IsCustom())
		{
			Session.Coins += ScaleCoins(CurrentTank ? CurrentTank->GetCoinReward() : KillCoins);
		}
	}

	if (CurrentTank)
	{
		DropPickup(*CurrentTank);
		SpawnSplitParts(*CurrentTank);
	}
}

void GameScene::SetUpEnemy(Vehicle& InEnemy, const bool bInCountsForWin)
{
	if (!bTestRun)
	{
		InEnemy.ApplyDifficulty(CurrentDifficulty());
	}
	if (InEnemy.GetAi())
	{
		InEnemy.GetAi()->ApplyFeatures(Level.AiFeatures);
	}
	InEnemy.SetOnKilledCallback([this, bInCountsForWin](GameObjectState& InObject)
		{ OnEnemyKilled(InObject, bInCountsForWin); });
	InEnemy.SetOnPhaseCallback([this](Vehicle& InBoss, const TankPhaseDef& InPhase)
		{
				if (!bFinished)
				{
					SpawnBeside(InBoss, InPhase.SummonConfig.View(), InPhase.SummonCount, InPhase.SummonSpacingTiles);
				} });
	if (InEnemy.HasPhases())
	{
		GameContext::Get<MusicManager>().Request(model::MusicMood::Intense);
	}
	events::Report("enemy.spawned");
	if (Script)
	{
		Script->OnEnemySpawned(InEnemy);
	}
}

void GameScene::SpawnSplitParts(const Vehicle& InEnemy)
{
	if (InEnemy.GetSplitCount() <= 0 || InEnemy.GetSplitInto().IsEmpty() || !InEnemy.GetVisual())
	{
		return;
	}
	DroneBay Bay;
	Bay.Config = std::string(InEnemy.GetSplitInto().View());
	Bay.Position = view::cocos::ToCocos(InEnemy.GetPosition());
	Bay.Back = cocos2d::Vec2(-InEnemy.GetDirection().X, -InEnemy.GetDirection().Y);
	Bay.Remaining = InEnemy.GetSplitCount();
	DroneBays.PushBack(Bay);
}

void GameScene::UpdateDroneBays(const float InDelta)
{
	constexpr float LaunchOffsetTiles = 0.5f;
	constexpr float MaxWaitSeconds = 3.0f;
	for (size_t Index = DroneBays.Size(); Index-- > 0;)
	{
		DroneBay& Bay = DroneBays[Index];
		Bay.Waited += InDelta;
		// The next part waits until the last one has left the doorway.
		if (Bay.Last && !Bay.Last->IsDestroying() && view::cocos::ToCocos(Bay.Last->GetPosition()).distance(Bay.Position) < TileSize * (LaunchOffsetTiles + 1.0f) && Bay.Waited < MaxWaitSeconds)
		{
			continue;
		}
		// Back first; a wall there turns the exit to a side, then to the front.
		const cocos2d::Vec2 Exits[] = { Bay.Back, cocos2d::Vec2(Bay.Back.y, -Bay.Back.x), cocos2d::Vec2(-Bay.Back.y, Bay.Back.x), -Bay.Back };
		bool bLaunched = false;
		for (const cocos2d::Vec2& Exit : Exits)
		{
			auto Part = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(Bay.Config, World, PositionOverride(Bay.Position + Exit * (TileSize * LaunchOffsetTiles)));
			if (!Part)
			{
				continue;
			}
			Part->SetBounds(view::cocos::FromCocos(Playfield));
			if (!Part->IsAreaFree(Part->GetCollisionRect()))
			{
				Part->Destroy();
				continue;
			}
			Part->TurnTo(model::TurnState::Normalize(std::atan2(Exit.x, Exit.y) * 180.0f / 3.14159265f));
			SetUpEnemy(*Part, false);
			Bay.Last = Part;
			Bay.Waited = 0.0f;
			--Bay.Remaining;
			bLaunched = true;
			break;
		}
		if (Bay.Remaining <= 0 || (!bLaunched && Bay.Waited > MaxWaitSeconds * 2.0f))
		{
			DroneBays.RemoveAt(Index);
		}
	}
}

void GameScene::SpawnBeside(const Vehicle& InEnemy, const std::string_view InConfig, const int InCount, const float InSpacingTiles)
{
	if (InCount <= 0 || InConfig.empty() || !InEnemy.GetVisual())
	{
		return;
	}
	const cocos2d::Vec2 Center = view::cocos::ToCocos(InEnemy.GetPosition());
	const cocos2d::Vec2 Side(InEnemy.GetDirection().Y, -InEnemy.GetDirection().X);
	const float Spacing = TileSize * InSpacingTiles;
	for (int Index = 0; Index < InCount; ++Index)
	{
		const float Offset = (Index - (InCount - 1) * 0.5f) * Spacing;
		auto Part = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(InConfig, World, PositionOverride(Center + Side * Offset));
		if (!Part)
		{
			continue;
		}
		Part->SetBounds(view::cocos::FromCocos(Playfield));
		// Born beside a wall or a wreck, a part would be stuck in it: it comes out of the wreck backwards, like a drone leaving its carrier.
		const model::Vec2f Born = Part->GetPosition();
		const model::Vec2f Back(-InEnemy.GetDirection().X, -InEnemy.GetDirection().Y);
		constexpr float BackStep = 0.5f;
		constexpr int BackSteps = 6;
		for (int Step = 0; Step <= BackSteps && !Part->IsAreaFree(Part->GetCollisionRectAt(Born + Back * (TileSize * BackStep * Step))); ++Step)
		{
			if (Step < BackSteps)
			{
				Part->SetPosition(Born + Back * (TileSize * BackStep * (Step + 1)));
			}
		}
		Part->TurnTo(model::TurnState::Normalize(InEnemy.GetRotation()));
		SetUpEnemy(*Part, false);
	}
}

void GameScene::DropPickup(const Vehicle& InEnemy)
{
	const float ChanceScale = bTestRun ? 1.0f : CurrentDifficulty().Drops;
	const std::optional<std::string> Pickup = Drops.Roll(std::string(InEnemy.GetDropTable().View()), model::GameRandom(), ChanceScale);
	if (!Pickup || !InEnemy.GetVisual())
	{
		return;
	}
	++Session.Drops;
	SpawnPickup(config_refs::ResolveName(*Pickup).View(), view::cocos::ToCocos(InEnemy.GetPosition()));
}

void GameScene::SpawnCrate(const cocos2d::Vec2& InPosition, const std::string_view InContents)
{
	model::JsonValue::Object Overrides = PositionOverride(InPosition);
	if (!InContents.empty())
	{
		Overrides.InsertOrAssign("contents", model::JsonValue(std::string(InContents)));
	}
	auto Crate = GameContext::Get<ObjectsFactory>().CreateFromConfig<GameObjectState>(ConfigPath(ids::configs::Crate), World, Overrides);
	if (!Crate)
	{
		return;
	}
	Crate->SetOnKilledCallback([this, InPosition](GameObjectState& InCrate)
		{
				const Wall* const Box = ObjectCast<Wall>(&InCrate);
				if (!Box)
				{
					return;
				}
				std::optional<std::string> Pickup;
				if (!Box->GetContents().empty())
				{
					Pickup = Box->GetContents();
				}
				else
				{
					Pickup = Drops.Roll(Box->GetDropTable(), model::GameRandom());
					if (Pickup)
					{
						Pickup = std::string(config_refs::ResolveName(*Pickup).View());
					}
				}
				if (Pickup)
				{
					SpawnPickup(*Pickup, InPosition);
				} });
}

void GameScene::SpawnPickup(const std::string_view InConfig, const cocos2d::Vec2& InPosition)
{
	model::JsonValue::Object Overrides = PositionOverride(InPosition);
	Overrides.InsertOrAssign("zorder", model::JsonValue(view::cocos::GetZOrder(model::RenderLayer::Pickups)));
	auto Dropped = GameContext::Get<ObjectsFactory>().CreateFromConfig<Pickup>(InConfig, World, Overrides);
	if (Dropped)
	{
		Dropped->SetOnPicked([this]()
			{
					++Session.DropsPicked;
					events::Report("pickup.taken"); });
		Dropped->SetOnCoins([this](const int InAmount)
			{
					if (!IsCustom())
					{
						Session.Coins += ScaleCoins(InAmount);
					} });
	}
}

void GameScene::OnPlayerKilled()
{
	Finish(false, ResultDelayLose);
}

void GameScene::Finish(const bool bInWon, const float InDelay)
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	bWon = bInWon;
	if (Replay)
	{
		StoreGhost();
		Replay->Finish();
	}

	if (bTestRun)
	{
		// A test run: report at once, no result screen and nothing saved.
		if (OnFinished)
		{
			OnFinished(bInWon);
		}
		return;
	}

	cocos2d::Action* const Delayed = cocos2d::Sequence::create(
		cocos2d::DelayTime::create(InDelay),
		cocos2d::CallFunc::create([this, bInWon]()
			{ ShowResult(bInWon); }),
		nullptr);
	Delayed->setTag(ResultActionTag);
	runAction(Delayed);
}

void GameScene::SkipResultDelay()
{
	if (getActionByTag(ResultActionTag))
	{
		stopActionByTag(ResultActionTag);
		ShowResult(bWon);
	}
}

void GameScene::ShowResult(const bool bInWon)
{
	if (IsPlayback())
	{
		// Nothing is earned or saved by watching.
		TArray<widgets::Overlay::ButtonSpec> Buttons;
		Buttons.PushBack({ Text("RESULT_RETRY"), [this]()
			{ Restart(); } });
		Buttons.PushBack({ Text("PAUSE_MENU"), [this]()
			{ Leave(); } });
		addChild(widgets::Overlay::create(Text("REPLAY_TITLE"), "", Buttons), ZOverlay);
		return;
	}
	TArray<std::string> NewAchievements;
	bool bCampaignHasNext = false;
	if (IsCampaignLevel())
	{
		ports::IStorage& Storage = GameContext::Get().GetStorage();
		model::CustomLibrary Library;
		Library.Load(Storage);
		if (bInWon)
		{
			Session.Coins += ScaleCoins(WinCoinsPerLevel * (Campaign.Position + 1));
			Library.RecordWin(Campaign.Id, Campaign.Position, Session.Coins);
			Library.Save(Storage);
		}
		const model::CampaignDef* const Found = Library.FindCampaign(Campaign.Id);
		bCampaignHasNext = bInWon && Found && Campaign.Position + 1 < static_cast<int>(Found->LevelIds.Size());
	}
	// Coins and progress are earned only in the real levels.
	if (!IsCustom())
	{
		auto& CurrentProfile = GameContext::Get<ProfileManager>().Get();
		if (bInWon)
		{
			Session.Coins += ScaleCoins(WinCoinsPerLevel * (LevelIndex + 1));
			CurrentProfile.LevelsCompleted = std::max(CurrentProfile.LevelsCompleted, LevelIndex + 1);
		}
		if (bInWon)
		{
			CurrentProfile.LevelDeaths.Remove(LevelIndex);
		}
		else if (CurrentDifficulty().bDeathPenalty)
		{
			++CurrentProfile.LevelDeaths[LevelIndex];
		}
		CurrentProfile.Coins += Session.Coins;
		CurrentProfile.BestScore = std::max(CurrentProfile.BestScore, Session.Score);
		int& ModeBest = CurrentProfile.BestScores[CurrentDifficulty().Id];
		ModeBest = std::max(ModeBest, Session.Score);
		AchievementManager& Achievements = GameContext::Get<AchievementManager>();
		for (const auto& Count : { std::make_pair(counters::Kills, Session.Kills), std::make_pair(counters::LevelsWon, bInWon ? 1 : 0),
				 std::make_pair(counters::PerfectLevels, bInWon && !bPlayerHurt ? 1 : 0), std::make_pair(counters::CoinsEarned, Session.Coins) })
		{
			for (const std::string& Id : Achievements.AddToCounter(Count.first, Count.second))
			{
				const model::AchievementDef* const Reached = Achievements.GetBook().Find(Id);
				NewAchievements.PushBack(Text(Reached ? Reached->NameKey : Id));
			}
		}
		GameContext::Get<ProfileManager>().Save();
	}

	GameContext::Get<AudioManager>().Play(bInWon ? ids::sounds::LevelComplete : ids::sounds::GameOver);

	std::string Message = bInWon ? "" : Text(LoseReasonKey) + "\n";
	Message += Text("RESULT_KILLS") + ": " + std::to_string(Session.Defeated) + "/" + std::to_string(Session.TotalEnemies)
			   + "\n" + Text("RESULT_SCORE") + ": " + std::to_string(Session.Score);
	if (!IsCustom() || (IsCampaignLevel() && bInWon))
	{
		Message += "\n" + Text("RESULT_COINS") + ": " + std::to_string(Session.Coins);
	}
	for (const std::string& Achievement : NewAchievements)
	{
		Message += "\n" + Text("RESULT_ACHIEVEMENT") + ": " + Achievement;
	}
	const int Deaths = IsCustom() ? 0 : GetLevelDeaths(LevelIndex);
	const model::DeathPenalty Penalty = LoadDeathPenalty();
	const int RepairCost = Penalty.GetRepairCost(Deaths);
	const bool bCanRepair = Deaths > 0 && GameContext::Get<ProfileManager>().Get().Coins >= RepairCost;
	if (Deaths > 0)
	{
		Message += "\n\n" + Text("RESULT_DAMAGED") + ": " + std::to_string(static_cast<int>(std::lround(Penalty.GetHealthShare(Deaths) * 100))) + "%"
				   + "\n" + Text("RESULT_REPAIR_COST") + ": " + std::to_string(RepairCost);
	}

	const bool bHasNext = IsCampaignLevel() ? bCampaignHasNext : (!IsCustom() && bInWon && LevelIndex + 1 < LevelLoader::GetBuiltinCount());
	if ((!IsCustom() || IsCampaignLevel()) && bInWon && !bHasNext)
	{
		Message += "\n\n" + Text("RESULT_ALL_DONE");
	}

	TArray<widgets::Overlay::ButtonSpec> CurrentButtons;
	if (bCanRepair)
	{
		CurrentButtons.PushBack({ Text("RESULT_REPAIR") + "  " + std::to_string(RepairCost), [this, RepairCost]()
			{
				auto& CurrentProfile = GameContext::Get<ProfileManager>().Get();
				CurrentProfile.Coins -= RepairCost;
				CurrentProfile.LevelDeaths.Remove(LevelIndex);
				GameContext::Get<ProfileManager>().Save();
				Restart();
			} });
	}
	if (bHasNext)
	{
		const int CurrentNext = LevelIndex + 1;
		const FPersistentString CampaignId = FPersistentString::Find(Campaign.Id);
		const int NextPosition = Campaign.Position + 1;
		CurrentButtons.PushBack({ Text("RESULT_NEXT"), [CurrentNext, CampaignId, NextPosition]()
			{
				SwitchScene(CampaignId.IsEmpty() ? GameScene::CreateScene(CurrentNext) : GameScene::CreateCampaignScene(CampaignId, NextPosition));
			} });
	}
	else
	{
		CurrentButtons.PushBack({ Text("RESULT_RETRY"), [this]()
			{
				Restart();
			} });
	}
	if (Replay && !Replay->GetSavedPath().empty())
	{
		CurrentButtons.PushBack({ Text("RESULT_WATCH"), [this, Saved = Replay->GetSavedPath()]()
			{ WatchReplay(Saved); } });
	}
	if (!IsCustom())
	{
		CurrentButtons.PushBack({ Text("RESULT_UPGRADES"), []()
			{
				SwitchScene(UpgradesScene::CreateScene());
			} });
	}
	CurrentButtons.PushBack({ Text(OpenedFrom == Origin::Editor ? "EDITOR_TITLE" : "PAUSE_MENU"), [this]()
		{
			Leave();
		} });

	addChild(widgets::Overlay::create(Text(bInWon ? "RESULT_WIN" : "RESULT_LOSE"), Message, CurrentButtons), ZOverlay);
}

void GameScene::TogglePause()
{
	SetPaused(!bPaused);
}

void GameScene::SetPaused(const bool bInPaused)
{
	if (bInPaused == bPaused)
	{
		return;
	}
	bPaused = bInPaused;
	GameContext::Get<AudioManager>().Play(ids::sounds::Pause);
	GameContext::Get<MusicManager>().SetPaused(bPaused);

	if (bPaused)
	{
		ShowPauseMenu();
		cocos2d::Director::getInstance()->pause();
	}
	else
	{
		cocos2d::Director::getInstance()->resume();
		HidePauseLayers();
	}
}

void GameScene::HidePauseLayers()
{
	for (cocos2d::Node** Layer : { &PauseOverlay, &OptionsOverlay })
	{
		if (*Layer)
		{
			GameContext::Get<HoverManager>().PopModal(*Layer);
			(*Layer)->removeFromParent();
			*Layer = nullptr;
		}
	}
}

void GameScene::SetAutoAi(const bool bInOn)
{
	constexpr std::string_view AutoAiBuffId = "cheat_auto_ai";
	if (bInOn)
	{
		Bot.Reset(new PlayerBot());
	}
	else
	{
		Bot.Reset();
	}
	if (!Player)
	{
		return;
	}
	if (bInOn)
	{
		BuffDef Marker;
		Marker.Id = FPersistentString{ AutoAiBuffId };
		Marker.Duration = -1.0f;
		Player->GetBuffs().Add(Marker);
	}
	else
	{
		Player->GetBuffs().Remove(AutoAiBuffId);
	}
	Player->RefreshStats();
}

void GameScene::ShowPauseMenu()
{
	HidePauseLayers();
	MenuBindings Bindings;
	Bindings.Conditions = {
		{ "from_editor", [this]()
			{
				return OpenedFrom == Origin::Editor;
			} },
		{ "from_menu", [this]()
			{
				return OpenedFrom != Origin::Editor;
			} }
	};
	Bindings.Actions = {
		{ "resume", [this]()
			{
				SetPaused(false);
			} },
		{ "options", [this]()
			{
				ShowOptions();
			} },
		{ "restart", [this]()
			{
				Restart();
			} },
		{ "leave", [this]()
			{
				Leave();
			} }
	};
	TArray<std::pair<std::string, TFunction<void(), UiCallbackInlineSize>>> Extra = ExtraPauseButtons;
	if constexpr (bHasDebugTools)
	{
		if (Player && !bTestRun && !IsPlayback())
		{
			// Cheats are buffs on the player; each press flips one and the pause menu is drawn again with the new state.
			const auto Label = [](const char* const InName, const bool bInOn)
			{
				return std::string(InName) + (bInOn ? ": on" : ": off");
			};
			Extra.EmplaceBack(Label("Invulnerable", Player->IsCheatInvulnerable()), [this]()
				{
					if (Player)
					{
						Player->SetCheatInvulnerable(!Player->IsCheatInvulnerable());
					}
					ShowPauseMenu(); });
			Extra.EmplaceBack(Label("Auto AI", Bot != nullptr), [this]()
				{
					SetAutoAi(!Bot);
					ShowPauseMenu(); });
			// Debug game speed: each press goes 1x, 2x, 4x, 0.5x and back; the engine's time scale carries it (the pause itself stops the director).
			const float Speed = cocos2d::Director::getInstance()->getScheduler()->getTimeScale();
			Extra.EmplaceBack("Speed: " + std::to_string(static_cast<int>(Speed * 10.0f + 0.5f) / 10) + (static_cast<int>(Speed * 10.0f + 0.5f) % 10 ? ".5" : "") + "x", []()
				{
					cocos2d::Scheduler* const Scheduler = cocos2d::Director::getInstance()->getScheduler();
					const float Current = Scheduler->getTimeScale();
					Scheduler->setTimeScale(Current < 0.9f ? 1.0f : (Current < 1.9f ? 2.0f : (Current < 3.9f ? 4.0f : 0.5f))); });
		}
	}
	Bindings.Slots["extra_pause"] = Extra;
	PauseOverlay = widgets::Overlay::CreateFromMenu(ids::menus::Pause, Bindings);
	addChild(PauseOverlay, ZOverlay);
	GameContext::Get<HoverManager>().PushModal(PauseOverlay);
}

void GameScene::ShowOptions()
{
	HidePauseLayers();
	OptionsOverlay = widgets::Overlay::CreateEmpty();
	OptionsOverlay->addChild(SettingsPanel::create(SettingsPanel::Place::Level, [this]()
		{ ShowPauseMenu(); }, [this]()
		{ ShowOptions(); }));
	OptionsOverlay->addChild(widgets::CreateControlHints(true), 1);
	addChild(OptionsOverlay, ZOverlay);
	GameContext::Get<HoverManager>().PushModal(OptionsOverlay);
}

void GameScene::OnBackKey()
{
	if (OptionsOverlay)
	{
		ShowPauseMenu();
		return;
	}
	TogglePause();
}

void GameScene::Restart()
{
	SetPaused(false);
	if (IsCampaignLevel())
	{
		SwitchScene(GameScene::CreateCampaignScene(Campaign.Id, Campaign.Position));
		return;
	}
	SwitchScene(IsCustom() ? GameScene::CreateCustomScene(OpenedFrom) : GameScene::CreateScene(LevelIndex));
}

void GameScene::Leave()
{
	SetPaused(false);
	SwitchScene(OpenedFrom == Origin::Editor ? EditorScene::CreateScene() : MenuScene::CreateScene());
}

} // namespace game::view::cocos
