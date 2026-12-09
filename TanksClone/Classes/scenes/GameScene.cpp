#include "scenes/GameScene.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <optional>
#include <string_view>

#include "core/BuildInfo.h"
#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/JsonConfigNode.h"
#include "core/ResourceIds.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "game/ResourceManifest.h"
#include "game/ai/PlayerBot.h"
#include "game/control/CommandsManager.h"
#include "game/control/PlayerInputController.h"
#include "view/cocos/fx/GradeLayer.h"
#include "view/cocos/fx/ParticleLayer.h"
#include "ui/TileMergeView.h"
#include "view/cocos/fx/ShockwaveLayer.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "model/base/ConfigNode.h"
#include "model/base/Log.h"
#include "model/base/Random.h"
#include "model/base/Scheduler.h"
#include "model/base/SimulationClock.h"
#include "model/combat/GameEvents.h"
#include "model/editor/CustomLibrary.h"
#include "model/render/MapCamera.h"
#include "platform/cocos/CocosClockDriver.h"
#include "scenes/EditorScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SceneUtils.h"
#include "scenes/battle/BattleCommon.h"
#include "scenes/battle/LevelResult.h"
#include "services/AudioManager.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "platform/DisplaySettings.h"
#include "services/GroundManager.h"
#include "services/LevelLegendManager.h"
#include "services/MusicManager.h"
#include "services/ProfileManager.h"
#include "services/UiStyle.h"
#include "services/UpgradeManager.h"
#include "templates/TStoredString.h"
#include "ui/ActionListener.h"
#include "ui/CocosConvert.h"
#include "ui/Hud.h"
#include "ui/RenderOrder.h"
#include "ui/Widgets.h"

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

	constexpr float ResultDelayWin = 15.0f; // time left to pick up the bonuses still on the map
	constexpr int ResultActionTag = 0x7e5;
	constexpr float ResultDelayLose = 1.4f;
	constexpr float CullMarginTiles = 2.0f;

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
	return Outcome.IsFinished();
}

bool GameScene::WasWon() const
{
	return Outcome.WasWon();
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
		AiDebug.Show(); // test runs keep the bot log (bot_*.log) and show the decisions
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
	// A level's own seed wins; otherwise the run's seed plus the level number: the look differs between runs, never within one.
	static const unsigned RunSeed = static_cast<unsigned>(model::GameRandom().GetSeed());
	const unsigned MergeSeed = Level.Seed ? *Level.Seed : (IsCustom() ? 7u : RunSeed + static_cast<unsigned>(InLevelIndex + 1));
	Scenery.BuildGround(Level, Tileset, MergeSeed, *PlayArea);

	World = Node::create();
	PlayArea->addChild(World, 1);
	Scenery.BuildStanding(*World);
	World->addChild(view::cocos::GradeLayer::Create(*PlayClip, Playfield.size), view::cocos::GetZOrder(model::RenderLayer::Grade));
	BattleLights.Attach(*World);
	World->addChild(view::cocos::ShockwaveLayer::Create(), view::cocos::GetZOrder(model::RenderLayer::Grade, 1));
	view::cocos::ParticleLayer::Create(*World, Playfield.size, Tileset);
	GameContext::Get<model::GameEvents>().Clear();
	GameContext::Get<model::Scheduler>().Clear();
	FTransientString::ClearTransientStrings();

	addChild(Hud::create(&Session), ZHud);
	InitParts();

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

void GameScene::InitParts()
{
	Director.Init({ World, &Playfield, &Session, &Level, &Spawner, &Script, Outcome.GetFinishedFlag(), bTestRun, IsCustom() });
	LightPanel.Init(*this, Scenery);
	PauseContext Menu;
	Menu.Host = this;
	Menu.ExtraButtons = &ExtraPauseButtons;
	Menu.bFromEditor = OpenedFrom == Origin::Editor;
	Menu.bAllowCheats = !bTestRun && !IsPlayback();
	Menu.GetPlayer = [this]()
	{ return Player; };
	Menu.IsAutoAi = [this]()
	{ return Bot != nullptr; };
	Menu.SetAutoAi = [this](const bool bInOn)
	{ SetAutoAi(bInOn); };
	Menu.Restart = [this]()
	{ Restart(); };
	Menu.Leave = [this]()
	{ Leave(); };
	Pause.Init(Menu);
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
	Director.LoadDrops();
	Spawner.Reset(new EnemySpawner(World, FromCocos(Playfield), Level, EnemySpawns));
	Spawner->OnSpawned = [this](Vehicle& InEnemy)
	{
		Director.SetUpEnemy(InEnemy, true);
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
				if (Outcome.IsFinished())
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
					Pause.SetPaused(true);
				}
				else if (InAction == model::InputAction::UiBack && Pause.IsPaused())
				{
					Pause.OnBackKey();
				} }, model::InputContext::Gameplay);
	if constexpr (bHasDebugTools)
	{
		AiDebug.Attach(*this, *World);
		AddActionHandler(this, [this](const model::InputAction InAction)
			{
					if (InAction == model::InputAction::ToggleAiDebug)
					{
						AiDebug.Toggle();
					}
					if (InAction == model::InputAction::ToggleTileDebug)
					{
						TilePanel.Toggle(*this, Scenery);
					}
					if (InAction == model::InputAction::ToggleLightDebug)
					{
						LightPanel.Toggle();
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
		cocos2d::DrawNode* const GhostLayer = cocos2d::DrawNode::create();
		Ghosts.SetLayer(GhostLayer);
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
	if (InDelta <= 0.0f || Outcome.IsFinished())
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
	for (int Count = 0; Count < MaxFramesPerPicture && !Outcome.IsFinished(); ++Count)
	{
		const model::ReplayFrame* const Frame = Replay->PeekFrame();
		if (!Frame)
		{
			// A recording that stops mid-level (left or crashed) ends here.
			if (!bTestRun)
			{
				Finish(Outcome.WasWon(), 0.0f);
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
	if (Outcome.IsFinished())
	{
		return;
	}
	Simulate(InDelta);
	if (Replay->IsCheckStep() && !Outcome.IsFinished())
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
	return Scenery.CountPendingBake();
}

int GameScene::BakeStep(const bool bInAllNow)
{
	return Scenery.BakeStep(bInAllNow);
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
		Ghosts.Store(Replay.Get());
		Replay->Finish();
	}
	if (bOverridesProfile)
	{
		GameContext::Get<ProfileManager>().EndOverride();
		bOverridesProfile = false;
	}
	GameContext::Get<model::SimulationClock>().SetTimeScale(1.0f);
	Pause.Reset();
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
							Outcome.SetLoseReason("RESULT_BASE_LOST");
							Finish(false, ResultDelayLose); });
		}
		break;
	}
	case model::TileRole::Pickup:
		Director.SpawnCrate(Position, ConfigPath(Config));
		break;
	case model::TileRole::Crate:
		Director.SpawnCrate(Position, "");
		break;
	case model::TileRole::Building:
	{
		// The tile marks the top left cell; the building stands on the cells it covers.
		const float Shift = (static_cast<float>(Entry->SizeTiles) - 1.0f) * 0.5f * TileSize;
		Director.SpawnBuilding(ConfigPath(Config), cocos2d::Vec2(Position.x + Shift, Position.y - Shift));
		break;
	}
	case model::TileRole::Prop:
		GameContext::Get<ObjectsFactory>().CreateFromConfig(ConfigPath(Config), World, PositionOverride(Position));
		break;
	case model::TileRole::Player:
		PlayerSpawn = Position;
		break;
	case model::TileRole::Spawner:
		EnemySpawns[Tile].PushBack(FromCocos(Position));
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
	if (CreatedWall && CreatedWall->HasMergeMaterial() && Scenery.GetWallMerge())
	{
		CreatedWall->SetMergeView(Scenery.GetWallMerge());
	}
	return Created;
}

namespace
{
	constexpr float IdleWaveDelay = 1.0e6f;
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
	GameScene* const NewScene = CreateEditorMap(Spawns.Get(Index).Caption, Spawns.GetTileset(), Spawns.BuildMap(Index));
	if (NewScene)
	{
		NewScene->LightPanel.OpenEditor(Spawns, Index);
	}
	return NewScene;
}

cocos2d::Scene* GameScene::CreateEffectsEditorScene(const std::string& InEffect)
{
	// bare ground, wide enough for the biggest blast; the tank and the idle spawner stand in the corners
	constexpr int Side = 11;
	model::LightEditorMap Map;
	for (int Row = 0; Row < Side; ++Row)
	{
		Map.Rows.PushBack(std::string(Side, '.'));
	}
	Map.Rows.Front().back() = model::LightEditorSpawns::EnemySpawnTile;
	Map.Rows.Back().front() = model::LightEditorSpawns::PlayerTile;
	GameScene* const NewScene = CreateEditorMap(std::string(), "field", Map);
	if (NewScene)
	{
		constexpr float Middle = Side * TileSize / 2.0f;
		NewScene->EffectsPanel.Open(*NewScene, *NewScene->World, cocos2d::Vec2(Middle, Middle));
		NewScene->EffectsPanel.Select(InEffect);
	}
	return NewScene;
}

GameScene* GameScene::CreateEditorMap(const std::string& InName, const std::string& InTileset, const model::LightEditorMap& InMap)
{
	LevelData Data;
	Data.Name = InName;
	Data.Tileset = InTileset;
	Data.Rows = InMap.Rows;
	Data.Ground = InMap.Ground;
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
	NewScene->SetFitMap(true);
	return NewScene;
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
	BannerLabel->setName("banner");
	addChild(BannerLabel, ZOverlay - 1);
	BannerLabel->runAction(cocos2d::Sequence::create(
		cocos2d::FadeIn::create(HudStyle.BannerFadeIn), cocos2d::DelayTime::create(HudStyle.BannerHold), cocos2d::FadeOut::create(HudStyle.BannerFadeOut), cocos2d::RemoveSelf::create(), nullptr));
}

void GameScene::update(const float InDelta)
{
	// A frame with no time passing (the test runner steps by hand and leaves the engine's own frames at time scale 0) must not run the game: enemy rolls would draw random numbers per drawn frame and make runs differ.
	// A recorded or replayed level is stepped by the clock driver instead.
	if (Outcome.IsFinished() || InDelta <= 0.0f || Replay)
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
	Scenery.RefreshGraphicsQuality();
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
	Director.Update(WorldDelta);
	AiDebug.Update(Bot.Get(), Player);
	Ghosts.Update(Replay.Get(), Elapsed, Player);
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

void GameScene::OnPlayerKilled()
{
	Finish(false, ResultDelayLose);
}

void GameScene::Finish(const bool bInWon, const float InDelay)
{
	if (!Outcome.Finish(bInWon))
	{
		return;
	}
	if (Replay)
	{
		Ghosts.Store(Replay.Get());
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

void GameScene::ShowResult(const bool bInWon)
{
	LevelResultContext Result;
	Result.Host = this;
	Result.Session = &Session;
	Result.LevelIndex = LevelIndex;
	Result.bCustom = IsCustom();
	Result.bPlayback = IsPlayback();
	Result.bFromEditor = OpenedFrom == Origin::Editor;
	Result.bPlayerHurt = bPlayerHurt;
	Result.CampaignId = Campaign.Id;
	Result.CampaignPosition = Campaign.Position;
	Result.LoseReasonKey = Outcome.GetLoseReason();
	Result.Restart = [this]()
	{ Restart(); };
	Result.Leave = [this]()
	{ Leave(); };
	if (Replay && !Replay->GetSavedPath().empty())
	{
		Result.Watch = [this, Saved = Replay->GetSavedPath()]()
		{ WatchReplay(Saved); };
	}
	ShowLevelResult(Result, bInWon);
}

void GameScene::SkipResultDelay()
{
	if (getActionByTag(ResultActionTag))
	{
		stopActionByTag(ResultActionTag);
		ShowResult(Outcome.WasWon());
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

void GameScene::Restart()
{
	Pause.SetPaused(false);
	if (IsCampaignLevel())
	{
		SwitchScene(GameScene::CreateCampaignScene(Campaign.Id, Campaign.Position));
		return;
	}
	SwitchScene(IsCustom() ? GameScene::CreateCustomScene(OpenedFrom) : GameScene::CreateScene(LevelIndex));
}

void GameScene::Leave()
{
	Pause.SetPaused(false);
	SwitchScene(OpenedFrom == Origin::Editor ? EditorScene::CreateScene() : MenuScene::CreateScene());
}

} // namespace game::view::cocos
