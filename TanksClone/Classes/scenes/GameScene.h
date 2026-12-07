#pragma once

#include <chrono>

#include "game/replay/ReplaySession.h"
#include "model/combat/TimeDilation.h"
#include "model/replay/GhostTrack.h"
#include "model/render/ScreenShake.h"
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "cocos2d.h"

#include "core/GameSession.h"
#include "game/ai/PlayerBot.h"
#include "game/level/EnemySpawner.h"
#include "game/level/LevelLoader.h"
#include "game/objects/GameObjectFwd.h"
#include "game/level/SceneScript.h"
#include "model/combat/DropRoller.h"
#include "model/editor/LightEditorSpawns.h"
#include "model/editor/LightFeatures.h"
#include "model/render/MapCamera.h"
#include "model/base/ResourceId.h"
#include "scenes/TypedScene.h"
#include "services/ResourceHolder.h"
#include "model/tilemerge/TileMergeSettings.h"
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
class TileMergeView;
class LayoutWidget;
/** One level being played: the map, the player, the enemies, the HUD, pause and result screens. */
class GameScene : public TypedScene<SceneKind::Game>
{
public:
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
		int Position = 0;
	};

	static GameScene* create(int InLevelIndex, Origin InOrigin, const LevelData* InProvided = nullptr, bool bInWithBot = true, ResourceHolder* InPreloaded = nullptr,
		const CampaignRef* InCampaign = nullptr);
	bool init(int InLevelIndex, Origin InOrigin, const LevelData* InProvided, bool bInWithBot, ResourceHolder* InPreloaded, const CampaignRef* InCampaign);

	/** Builds one tile (or one level object) of the map; false once everything is built. */
	bool BuildStep();
	void FinishInit();
	void SpawnObject(const model::ResourceId& InConfig, const cocos2d::Vec2& InPosition, int InZOrder);
	model::TileMergeSettings LoadTileMergeSettings() const;
	/** Rebuilds the merged walls and floor when the graphics quality changed in the options during play. */
	void RefreshGraphicsQuality();
	void BuildTileDebugPanel();
	void BuildLightDebugPanel();
	void BuildLightPanels();
	void BuildLightSpawnerPanel();
	void RemoveLightPanels();
	void RefreshLightControls();
	void ApplyLightEdit();
	void SaveLightClasses(LayoutWidget* InButton);
	void ApplyTuning();
	TileMergeView* CreateFloorMerge(const model::TileMergeSettings& InSettings, unsigned InSeed) const;
	/** Stands tree clumps along the edge of the forest floor, above the tanks. */
	void AddForestSprites(const model::TileMergeSettings& InSettings, cocos2d::Node* InParent, unsigned InSeed) const;
	TArray<std::uint8_t> BuildWallMask() const;
	TArray<std::uint8_t> BuildGroundMask(model::MergeMaterial InMaterial) const;
	GameObjectState* SpawnWall(const model::ResourceId& InConfig, const cocos2d::Vec2& InPosition);
	void SpawnPlayer(const cocos2d::Vec2& InPosition);
	void ShowBanner(const std::string& InText);

	void OnEnemyKilled(GameObjectState& InEnemy, bool bInCountsForWin);
	void DropPickup(const Vehicle& InEnemy);
	void SpawnPickup(std::string_view InConfig, const cocos2d::Vec2& InPosition);
	void SpawnCrate(const cocos2d::Vec2& InPosition, std::string_view InContents);
	void SpawnSplitParts(const Vehicle& InEnemy);
	void UpdateDroneBays(float InDelta);
	void CullObjects(const model::RectF& InView);

	/** A dead carrier's bay: it launches its parts one after another from behind the wreck, the next only when the previous has driven clear. */
	struct DroneBay
	{
		std::string Config;
		cocos2d::Vec2 Position;
		cocos2d::Vec2 Back;
		int Remaining = 0;
		float Waited = 0.0f;
		THandle<Vehicle> Last;
	};
	TArray<DroneBay> DroneBays;
	void SpawnBeside(const Vehicle& InEnemy, std::string_view InConfig, int InCount, float InSpacingTiles);
	void SkipResultDelay();
	void SetUpEnemy(Vehicle& InEnemy, bool bInCountsForWin);
	void OnPlayerKilled();
	void UpdateAiDebug();
	void UpdateCamera(float InDelta);
	/** The cheat that lets the bot drive the player; a buff marks it on the player. */
	void SetAutoAi(bool bInOn);
	void DrawBotDebug(std::string& InOutPanel);
	void Finish(bool bInWon, float InDelay);
	void ShowResult(bool bInWon);

	void TogglePause();
	void SetPaused(bool bInPaused);
	void ShowPauseMenu();
	void ShowOptions();
	void HidePauseLayers();
	void OnBackKey();
	void Restart();
	void Leave();

	bool IsCustom() const;
	bool IsCampaignLevel() const { return !Campaign.Id.empty(); }

	int LevelIndex = 0;
	CampaignRef Campaign;
	Origin OpenedFrom = Origin::Menu;
	TUniquePtr<ReplaySession> Replay;
	void StartReplay(ReplayRequest InRequest);
	void AttachReplay();
	/** The frame of a level that records or plays back: clock, commands and simulation together. */
	void RunFrame(float InDelta, std::chrono::microseconds InBudget);
	void AdvanceGame(float InDelta, std::chrono::microseconds InBudget);
	bool IsPlayback() const { return Replay && Replay->IsPlayback(); }
	void WatchReplay(const std::filesystem::path& InPath);
	void StoreGhost();
	void UpdateGhosts();
	void UpdateSlowMotion(float InDelta);
	model::TimeDilation Dilation;
	cocos2d::LayerColor* SlowTint = nullptr;
	cocos2d::Label* SlowLabel = nullptr;
	model::GhostTrack Ghost;
	cocos2d::DrawNode* GhostLayer = nullptr;
	float PlaybackBacklog = 0.0f;
	bool bOverridesProfile = false;
	void Simulate(float InDelta);
	void UpdateBot(float InDelta);
	/** Shakes the view for the hits and kills reported since the last frame. */
	model::Vec2f UpdateShake(float InDelta);
	model::ScreenShake Shake;
	int ShakeSeen[3] = {};
	TArray<std::pair<std::string, TFunction<void(), UiCallbackInlineSize>>> ExtraPauseButtons;
	LevelData Level;
	TUniquePtr<ResourceHolder> Resources;
	std::string Tileset;
	model::GameSession Session;
	cocos2d::Rect Playfield;

	cocos2d::Node* World = nullptr;
	int AppliedQuality = -1;
	TileMergeView* WallMerge = nullptr;
	TileMergeView* FloorMerge = nullptr;
	LayoutWidget* TileDebugPanel = nullptr;
	LayoutWidget* LightDebugPanel = nullptr;
	LayoutWidget* LightClassPanel = nullptr;
	LayoutWidget* LightSpawnPanel = nullptr;
	TArray<LayoutWidget*> LightRowItems;
	TArray<LayoutWidget*> LightScaleItems;
	TArray<LayoutWidget*> LightClassItems;
	bool bLightEditor = false;
	int LightSpawnIndex = 0;
	model::LightEditorSpawns LightSpawns;
	TArray<LayoutWidget*> LightFeatureItems;
	model::LitClass LightEditClass = model::LitClass::Tank;
	model::TileMergeSettings TuneSettings;
	bool bTuneReady = false;
	cocos2d::ClippingRectangleNode* PlayClip = nullptr;
	cocos2d::Node* PlayArea = nullptr;
	model::Vec2f CameraFocus;
	cocos2d::Node* PauseOverlay = nullptr;
	cocos2d::Node* OptionsOverlay = nullptr;
	TUniquePtr<EnemySpawner> Spawner;
	TUniquePtr<SceneScript> Script;
	cocos2d::Vec2 PlayerSpawn;
	enum class LoadPhaseKind
	{
		Build,
		Bake,
		Done
	};
	LoadPhaseKind LoadPhase = LoadPhaseKind::Build;
	int BuildIndex = 0;
	int BakeTotal = 1;
	TMap<char, TArray<cocos2d::Vec2>> EnemySpawns;

	bool bPaused = false;
	bool bShowAiDebug = false;
	cocos2d::Node* AiDebugLayer = nullptr;
	cocos2d::DrawNode* AiDebugDraw = nullptr;
	TArray<cocos2d::Label*> AiDebugLabels;
	cocos2d::Label* AiDebugPanel = nullptr;
	cocos2d::Label* AiBotPanel = nullptr;
	cocos2d::DrawNode* AiPanelBackground = nullptr;
	bool bFinished = false;
	std::string LoseReasonKey = "RESULT_TANK_LOST";
	bool bWon = false;
	float Elapsed = 0.0f;
	TUniquePtr<PlayerBot> Bot;
	bool bTestRun = false;
	bool bFitMap = false;
	Vehicle* Player = nullptr;
	bool bPlayerHurt = false;
	int PlayerHealth = 0;
	model::DropRoller Drops;
};
} // namespace game::view::cocos
