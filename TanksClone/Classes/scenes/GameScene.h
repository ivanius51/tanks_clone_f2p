#pragma once

#include "view/cocos/fx/BattleLightLayer.h"
#include <chrono>

#include "game/replay/ReplaySession.h"
#include "model/render/ScreenShake.h"
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "cocos2d.h"

#include "core/GameSession.h"
#include "game/level/LevelSimulation.h"
#include "model/combat/LevelOutcome.h"
#include "game/ai/PlayerBot.h"
#include "game/level/EnemySpawner.h"
#include "game/level/LevelLoader.h"
#include "game/objects/GameObjectFwd.h"
#include "game/level/SceneScript.h"
#include "model/render/MapCamera.h"
#include "model/base/ResourceId.h"
#include "scenes/TypedScene.h"
#include "scenes/battle/AiDebugOverlay.h"
#include "game/level/BattleDirector.h"
#include "game/level/LevelBuilder.h"
#include "scenes/battle/GhostTrails.h"
#include "scenes/battle/LevelScenery.h"
#include "scenes/battle/EffectsEditorPanel.h"
#include "scenes/battle/LightTuningPanel.h"
#include "scenes/battle/PauseMenu.h"
#include "scenes/battle/TileTuningPanel.h"
#include "services/ResourceHolder.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TUniquePtr.h"
#include "templates/TStoredString.h"

namespace game
{
class Vehicle;
}

namespace game::view::cocos
{
/** One level being played: the map, the player, the enemies, the HUD, pause and result screens. */
class GameScene : public TypedScene<SceneKind::Game>
{
public:
	/** Clean pictures of a test run (the showcase): no bot overlay and no title over the field. */
	void HideForPicture()
	{
		AiDebug.Hide();
		removeChildByName("banner");
	}

	enum class Origin
	{
		Menu,
		Editor
	};

	static cocos2d::Scene* CreateScene(int InLevelIndex);
	static cocos2d::Scene* CreateScene(int InLevelIndex, ResourceHolder InPreloaded);
	static cocos2d::Scene* CreateCustomScene(Origin InOrigin);
	static cocos2d::Scene* CreateCampaignScene(const std::string& InCampaignId, int InPosition);
	static cocos2d::Scene* CreateCampaignScene(FPersistentString InCampaignId, int InPosition);

	/** The lighting editor: a 3x3 map with the chosen object in the middle and the light panels always shown. */
	static cocos2d::Scene* CreateLightEditorScene(int InSpawnIndex);
	/** The effects editor on a plain map; InEffect picks the one shown first. */
	static cocos2d::Scene* CreateEffectsEditorScene(const std::string& InEffect = std::string());

	static cocos2d::Scene* CreateForTest(const LevelData& InLevel, bool bInWithBot = true);

	float GetMapScale() const { return PlayArea ? PlayArea->getScale() : 1.0f; }
	cocos2d::Vec2 GetMapOffset() const { return PlayArea ? PlayArea->getPosition() : cocos2d::Vec2::ZERO; }
	/** Shows the whole map instead of covering the view; the profile map scale is ignored. */
	void SetFitMap(const bool bInFit) { bFitMap = bInFit; }
	/** Bakes the dirty map chunks: all now on this thread, or a step of the workers that run in the background; returns how many are left. */
	int BakeStep(bool bInAllNow);
	/** One small unit of the time-sliced load (build the map, then bake it); false when the level is ready to play. */
	bool LoadStep();
	float GetLoadProgress() const;
	int CountPendingBake() const;
	void AddPauseButton(const std::string& InTitle, const TFunction<void(), UiCallbackInlineSize>& InAction);
	bool IsFinished() const;
	bool WasWon() const;
	float GetElapsed() const;
	const model::GameSession& GetSession() const;
	const EnemySpawner* GetSpawner() const;
	const PlayerBot* GetBot() const;
	void SetBotMode(EBotMode InMode);
	TFunction<void(bool), UiCallbackInlineSize> OnFinished;

	void onEnterTransitionDidFinish() override;
	void onEnter() override;
	void onExit() override;
	void update(float InDelta) override;
	/** Null unless this level is being recorded or played back. */
	const ReplaySession* GetReplaySession() const { return Replay.Get(); }
	/** The exact state of the tanks, bullets and the game's random numbers. */
	std::uint64_t ComputeStateHash() const;

private:
	static constexpr int CustomLevel = -1;

	struct CampaignRef
	{
		std::string Id;
		int Position{ 0 };
	};

	static GameScene* create(int InLevelIndex, Origin InOrigin, const LevelData* InProvided = nullptr, bool bInWithBot = true, ResourceHolder* InPreloaded = nullptr,
		const CampaignRef* InCampaign = nullptr);
	bool init(int InLevelIndex, Origin InOrigin, const LevelData* InProvided, bool bInWithBot, ResourceHolder* InPreloaded, const CampaignRef* InCampaign);

	/** Hands the scene's state to its parts. */
	void InitParts();
	void FinishInit();
	void SpawnPlayer(const cocos2d::Vec2& InPosition);
	/** What the seat's tank starts with: the seat's profile, or the recording during playback. */
	model::SeatLoadout MakeSeatLoadout(std::size_t InSeat);
	void RecordSeatDeath(std::size_t InSeat);
	/** The profile each seat's tank started with: its death is that profile's, even if the seat has another by now. */
	FPersistentString SeatProfiles[model::MaxPlayerSlots];
	void ShowBanner(const std::string& InText);
	/** Player 2 joining, losing their pad or leaving: a line on screen, and a pause when the pad is lost. */
	void WatchPlayerSlots(float InDelta);
	void ShowToast(const std::string& InText);
	/** 0 nobody, 1 playing, 2 pad lost. */
	int SecondSlotState{ 0 };

	void CullObjects(const model::RectF& InView);

	void SkipResultDelay();
	/** Counts the delay before the result screen; shows it when due. */
	void TickResult(float InDelta);
	void SetUpEnemy(Vehicle& InEnemy, bool bInCountsForWin);
	void OnPlayerKilled();
	void UpdateCamera(float InDelta);
	/** The cheat that lets the bot drive the player; a buff marks it on the player. */
	void SetAutoAi(bool bInOn);
	void Finish(bool bInWon, float InDelay);
	void ShowResult(bool bInWon);

	void Restart();
	void Leave();

	bool IsCustom() const;
	bool IsCampaignLevel() const { return !Campaign.Id.empty(); }

	int LevelIndex{ 0 };
	CampaignRef Campaign;
	Origin OpenedFrom{ Origin::Menu };
	TUniquePtr<ReplaySession> Replay;
	void StartReplay(ReplayRequest InRequest);
	void AttachReplay();
	/** The frame of a level that records or plays back: clock, commands and simulation together. */
	void RunFrame(float InDelta, std::chrono::microseconds InBudget);
	void AdvanceGame(float InDelta, std::chrono::microseconds InBudget);
	bool IsPlayback() const { return Replay && Replay->IsPlayback(); }
	void WatchReplay(const std::filesystem::path& InPath);
	void UpdateSlowMotion(float InWorldScale);
	view::cocos::BattleLightLayer BattleLights;
	cocos2d::LayerColor* SlowTint{ nullptr };
	float PlaybackBacklog{ 0.0f };
	bool bOverridesProfile{ false };
	void Simulate(float InDelta);
	void UpdateBot(float InDelta);
	/** Shakes the view for the hits and kills reported since the last frame. */
	model::Vec2f UpdateShake(float InDelta);
	model::ScreenShake Shake;
	int ShakeSeen[3] = {};
	TArray<std::pair<std::string, TFunction<void(), UiCallbackInlineSize>>> ExtraPauseButtons;
	LevelScenery Scenery;
	BattleDirector Director;
	PauseMenu Pause;
	TileTuningPanel TilePanel;
	LightTuningPanel LightPanel;
	EffectsEditorPanel EffectsPanel;
	/** A quiet level for a debug editor: no enemy ever comes. */
	static GameScene* CreateEditorMap(const std::string& InName, const std::string& InTileset, const model::LightEditorMap& InMap);
	AiDebugOverlay AiDebug;
	GhostTrails Ghosts;
	LevelData Level;
	TUniquePtr<ResourceHolder> Resources;
	std::string Tileset;
	model::GameSession Session;
	cocos2d::Rect Playfield;
	model::RectF PlayfieldModel;

	cocos2d::Node* World{ nullptr };
	cocos2d::ClippingRectangleNode* PlayClip{ nullptr };
	cocos2d::Node* PlayArea{ nullptr };
	model::Vec2f CameraFocus;
	TUniquePtr<EnemySpawner> Spawner;
	TUniquePtr<SceneScript> Script;
	TUniquePtr<LevelBuilder> Builder;
	enum class LoadPhaseKind
	{
		Build,
		Bake,
		Done
	};
	LoadPhaseKind LoadPhase{ LoadPhaseKind::Build };
	int BakeTotal{ 1 };

	model::LevelOutcome Outcome;
	LevelSimulation Sim{ Spawner, Script, Outcome };
	float Elapsed{ 0.0f };
	TUniquePtr<PlayerBot> Bot;
	bool bTestRun{ false };
	bool bFitMap{ false };
	Vehicle* Player{ nullptr };
	bool bPlayerHurt{ false };
	int PlayerHealth{ 0 };
};
} // namespace game::view::cocos
