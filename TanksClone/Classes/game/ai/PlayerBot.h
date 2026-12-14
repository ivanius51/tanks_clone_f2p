#pragma once

#include <string>

#include "model/base/Random.h"
#include "model/ai/UtilityTable.h"

#include <cstdio>

#include "core/ObjectEnums.h"
#include <string>
#include <utility>

#include "game/ai/AiSettings.h"
#include "model/base/MathTypesFwd.h"
#include "model/physics/GridPath.h"
#include "templates/TContainers.h"

namespace game::model
{
class ResourceId;
}

namespace game
{
class Vehicle;
class Pickup;

/** Smart: the full decision tables. Patrol: drives left and right, never fires (a target dummy for enemy tests). Rush: drives straight at the nearest enemy and fires without pause. */
enum class EBotMode
{
	Smart,
	Patrol,
	Rush
};

/**
 * A stand-in for the human player, used by the automatic level tests. Every frame it drives the player's tank
 * through the same commands a human would give: it heads for the nearest enemy, lines up with it, fires,
 * and uses its skills when enemies are close. Out of shells it switches to a gun that needs none, and back when
 * shells are picked up.
 */
class PlayerBot
{
public:
	/** The path cells the bot is following, for debug views. */
	const TArray<model::GridCell>& GetFollowedPath() const { return Followed; }
	PlayerBot();
	/** A brain for any tank (a boss): drives InDriven with the tables of a saved preset and hunts the other team. */
	PlayerBot(Vehicle& InDriven, const model::ResourceId& InPreset);
	~PlayerBot();

	void Update(float InDelta);
	void Halt();
	bool HasUsedFreeWeapon() const;
	int GetShotsFired() const { return ShotsFired; }
	int GetDamageTaken() const { return DamageTaken; }
	int GetHitsTaken() const { return HitsTaken; }
	ECommandType GetLastMove() const;
	const PlayerBotSettings& GetSettings() const;
	void SetSettings(const PlayerBotSettings& InSettings);

	/** What the bot sees and tries, for the F4 overlay: the path it follows, the cells the path finder thinks are walls, and a log of its decisions. */
	struct DebugInfo
	{
		bool bEnabled{ false };
		model::Vec2f Target;
		TArray<model::GridCell> Path;
		TArray<std::pair<model::GridCell, model::CellPass>> Cells;
		TArray<std::string> Log;
		std::string Summary;
	};
	void SetMode(EBotMode InMode);
	void SetDebug(bool bInEnabled);
	const DebugInfo& GetDebug() const { return Debug; }

private:
	void Think();
	void ChooseWeapon(Vehicle& InPlayer);
	float WeaponRange(const Vehicle& InPlayer) const;
	const Vehicle* FindTarget(const Vehicle& InPlayer) const;
	const Pickup* ChoosePickup(const Vehicle& InPlayer, const Vehicle* InEnemy);
	void FireAndUse(Vehicle& InPlayer, float InDelta);
	ECommandType ChooseMoveTowards(const Vehicle& InPlayer, const model::Vec2f& InDelta);
	const TArray<model::GridCell>& FollowedPath(const Vehicle& InPlayer, const model::Vec2f& InTarget);
	ECommandType ChooseMoveWithoutEnemies(const Vehicle& InPlayer);
	void GiveMove(Vehicle& InPlayer, ECommandType InMove);
	void Note(const std::string& InLine);
	void Trace(const char* InKind, const model::UtilityTable& InTable, const model::UtilityInputs& InInputs, const std::string& InChosen, const Vehicle& InPlayer);
	std::string FileStem();
	void RecordThought(const Vehicle& InPlayer, const model::Vec2f* InEnemy, ECommandType InMove);

	void UpdateSimple(Vehicle& InPlayer, float InDelta);

	/** What the bot knows about its own danger, refreshed every frame; fed to every table as inputs. */
	struct Situation
	{
		float HpShare{ 1.0f };
		float HpLost{ 0.0f };
		float EnemiesNear{ 0.0f };
		float EnemiesAlive{ 0.0f };
		float NearestTiles{ 99.0f };
		float Threat{ 0.0f };
		float Exposed{ 0.0f };
		float ReloadLeft{ 0.0f };
		// Shells that will hit (walls counted) and what can be done about the nearest one.
		float ImpactSeconds{ 99.0f };
		float ShellsIncoming{ 0.0f };
		float CanEscape{ 0.0f };
		float CanBlock{ 0.0f };
		float CanKillFirst{ 0.0f };
		// Standing where a mortar shell comes down, or on an enemy mine: the way out.
		bool bHazard{ false };
		model::Vec2f HazardAway;
		model::Vec2f BlockFacing;
		float SpeedFactor{ 1.0f };
		float EnemySlowed{ 0.0f };
		model::Vec2f NearestPosition;
		model::Vec2f DodgeAway;
	};
	void UpdateSituation(const Vehicle& InPlayer, float InDelta);
	void AddSituation(model::UtilityInputs& OutInputs) const;
	ECommandType SurvivalMove(const std::string& InDecision, const Vehicle& InPlayer) const;
	void ReportDeath();

	EBotMode Mode{ EBotMode::Smart };
	float SimpleTimer{ 0.0f };
	int ShotsFired{ 0 };
	bool bPatrolRight{ false };
	PlayerBotSettings Settings;
	model::UtilityTable DecisionTable;
	std::string WallDecision;
	model::UtilityTable MoveTable;
	model::UtilityTable AbilityTable;
	model::UtilityTable WeaponTable;
	model::UtilityTable EscapeTable;
	model::UtilityTable TargetTable;
	model::UtilityTable PickupTable;
	const Pickup* PickupGoal{ nullptr };
	TArray<std::string> ReportedMissing;
	std::string MoveDecision;
	std::string MoveWhy;
	float LastWallNote{ 0.0f };
	float ThinkTimer{ 0.0f };
	float BlockedTimer{ 0.0f };
	bool bUsedFreeWeapon{ false };
	ECommandType LastMove{ ECommandType::Undefined };
	/** The bot's own random numbers: a replay has no bot, so it must not draw from the game's. */
	model::Random Choices{ model::GameRandom().GetSeed() };
	DebugInfo Debug;
	float StillSeconds{ 0.0f };
	float StandSeconds{ 0.0f };
	model::Vec2f LastPosition;
	float Clock{ 0.0f };
	bool bFollowingPath{ false };
	int HoldThinks{ 0 };
	model::Vec2f AnchorPosition;
	float AnchorSince{ 0.0f };
	const Vehicle* BannedTarget{ nullptr };
	float BannedUntil{ 0.0f };
	// A bonus the bot got stuck on is left alone for a while, like a banned enemy.
	const Pickup* BannedPickup{ nullptr };
	float BannedPickupUntil{ 0.0f };
	TArray<model::GridCell> Followed;
	float FollowedSince{ 0.0f };
	const Vehicle* Target{ nullptr };
	float WallWaitSeconds{ 0.0f };
	float EscapeSeconds{ 0.0f };
	std::string LastNote;
	int LastNoteCount{ 0 };
	std::FILE* LogFile{ nullptr };
	std::FILE* TraceFile{ nullptr };
	std::string Stem;
	std::string LastTraceKey;
	float LastTraceClock{ -10.0f };
	Vehicle* Driven{ nullptr };
	/** The best of the four facings for a shot at one enemy. */
	struct Aim
	{
		float Now{ 0.0f };
		float Turned{ 0.0f };
		float Seconds{ 99.0f };
		model::Vec2f Facing;
	};
	static float TurnSeconds(const Vehicle& InPlayer, const model::Vec2f& InFacing);
	/** False when a shot along InFacing would land on the own base or the bricks around it. */
	static bool IsBaseSafe(const Vehicle& InPlayer, const model::Vec2f& InFacing);
	static Aim AimAt(const Vehicle& InPlayer, const Vehicle& InEnemy);
	/** Turns to InFacing without driving and shoots; the shot is queued until the turn ends. */
	void TurnAndShoot(Vehicle& InPlayer, const model::Vec2f& InFacing);
	Aim TargetAim;
	Situation Danger;
	int LastHealth{ -1 };
	int DamageTaken{ 0 };
	int HitsTaken{ 0 };
	bool bDeathReported{ false };
	std::string LastDamage;
};
} // namespace game
