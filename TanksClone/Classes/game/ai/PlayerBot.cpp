#include "game/ai/PlayerBot.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>

#include "game/ai/AiQueries.h"
#include "core/GameConstants.h"
#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/ObjectsFactory.h"
#include "game/control/GameCommand.h"
#include "game/objects/Bullet.h"
#include "model/ai/AiTactics.h"
#include "game/objects/Pickup.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "model/base/Log.h"
#include "model/base/ConfigNode.h"
#include "model/ai/ShotSolver.h"
#include "model/base/MathTypes.h"

namespace game
{

namespace
{
	// Centring in a path cell is fine work: a frame step of a fast tank is a few pixels, a full think interval is dozens.
	constexpr float PathThinkInterval{ 0.04f };
	constexpr int MaxHoldThinks{ 16 };
	constexpr float MoveStickiness{ 0.15f };
	constexpr float WallNoteInterval{ 0.7f };
	constexpr float WallStickiness{ 0.2f };
	constexpr float MaxFollowSeconds{ 4.0f };
	constexpr float StuckEscapeDuration{ 0.7f };
	constexpr float BanSeconds{ 12.0f };
	constexpr int HoldBreakThinks{ 6 };
	// An enemy this close (tiles) is a danger; a bullet that reaches the tank within this many seconds is a threat; the share of health lost is remembered this long.
	constexpr float DangerTiles{ 7.0f };
	constexpr float ThreatLookahead{ 0.8f };
	constexpr float HpLostMemorySeconds{ 4.0f };

	Vehicle* FindDrivablePlayer()
	{
		Vehicle* Player{ AiQueries::FindPlayer() };
		return Player && Player->IsInWorld() ? Player : nullptr;
	}

	// Current speed over base speed: below 1 while a debuff (a side hit, mud) slows the tank.
	float SpeedFactorOf(const Vehicle& InTank)
	{
		const float Base{ InTank.GetStats().GetBase(model::StatType::Speed) };
		return Base > 0.0f ? std::min(1.0f, InTank.GetStats().Get(model::StatType::Speed) / Base) : 1.0f;
	}

	const char* MoveName(const ECommandType InMove)
	{
		switch (InMove)
		{
		case ECommandType::MoveForward:
			return "up";
		case ECommandType::MoveBack:
			return "down";
		case ECommandType::MoveLeft:
			return "left";
		case ECommandType::MoveRight:
			return "right";
		case ECommandType::Stop:
			return "stop";
		default:
			return "none";
		}
	}

	// What the path may spend to go through a breakable wall instead of around it.
	constexpr int PathBreakCost{ 4 };

	model::Vec2f AxisTowards(const model::Vec2f& InDelta, const bool bInVertical)
	{
		return bInVertical ? model::Vec2f(0.0f, InDelta.Y > 0.0f ? 1.0f : -1.0f) : model::Vec2f(InDelta.X > 0.0f ? 1.0f : -1.0f, 0.0f);
	}
}

PlayerBot::PlayerBot()
	: Settings(AiSettingsLoader::LoadPlayerBot())
	, DecisionTable(AiSettingsLoader::LoadPlayerBotTable())
	, MoveTable(AiSettingsLoader::LoadPlayerBotMoveTable())
	, AbilityTable(AiSettingsLoader::LoadPlayerBotAbilityTable())
	, WeaponTable(AiSettingsLoader::LoadPlayerBotWeaponTable())
	, EscapeTable(AiSettingsLoader::LoadPlayerBotEscapeTable())
	, TargetTable(AiSettingsLoader::LoadPlayerBotTargetTable())
	, PickupTable(AiSettingsLoader::LoadPlayerBotPickupTable())
{
}

PlayerBot::PlayerBot(Vehicle& InDriven, const model::ResourceId& InPreset)
	: Settings(AiSettingsLoader::LoadPlayerBot())
	, DecisionTable(AiSettingsLoader::LoadBotPresetTable(InPreset, "utility"))
	, MoveTable(AiSettingsLoader::LoadBotPresetTable(InPreset, "move"))
	, AbilityTable(AiSettingsLoader::LoadBotPresetTable(InPreset, "ability"))
	, WeaponTable(AiSettingsLoader::LoadBotPresetTable(InPreset, "weapon"))
	, EscapeTable(AiSettingsLoader::LoadBotPresetTable(InPreset, "escape"))
	, TargetTable(AiSettingsLoader::LoadBotPresetTable(InPreset, "target"))
	, PickupTable(AiSettingsLoader::LoadBotPresetTable(InPreset, "pickup"))
	, Driven(&InDriven)
{
}

PlayerBot::~PlayerBot()
{
	if (TraceFile)
	{
		std::fclose(TraceFile);
	}
	if (LogFile)
	{
		std::fclose(LogFile);
	}
}

void PlayerBot::Update(const float InDelta)
{
	Vehicle* Player{ Driven ? Driven : FindDrivablePlayer() };
	if (Player && Player->IsDestroying())
	{
		ReportDeath();
	}
	if (!Player || Player->IsDestroying())
	{
		return;
	}

	if (Mode != EBotMode::Smart)
	{
		UpdateSimple(*Player, InDelta);
		return;
	}
	Clock += InDelta;
	UpdateSituation(*Player, InDelta);
	ChooseWeapon(*Player);
	const model::Vec2f Moved{ Player->GetPosition() - LastPosition };
	StillSeconds = (Moved.X * Moved.X + Moved.Y * Moved.Y < 1.0f && LastMove != ECommandType::Stop) ? StillSeconds + InDelta : 0.0f;
	StandSeconds = Moved.X * Moved.X + Moved.Y * Moved.Y < 1.0f ? StandSeconds + InDelta : 0.0f;
	LastPosition = Player->GetPosition();
	if (Debug.bEnabled && StillSeconds > 1.0f && StillSeconds - InDelta <= 1.0f)
	{
		Note("STUCK: not moving for 1 s, move=" + std::string(MoveName(LastMove)) + (Player->IsBlocked() ? " blocked" : " not blocked"));
	}
	// Nothing the bot tries gets it going (a blocker it cannot see, a corner): break out with a random move for a moment.
	model::UtilityInputs EscapeInputs;
	EscapeInputs.Set("still_seconds", StillSeconds);
	if (Player->GetPosition().DistanceTo(AnchorPosition) > TileSize * 3.0f)
	{
		AnchorPosition = Player->GetPosition();
		AnchorSince = Clock;
	}
	EscapeInputs.Set("wander_seconds", Clock - AnchorSince);
	const std::string Unstick{ EscapeSeconds <= 0.0f ? EscapeTable.Choose(EscapeInputs) : std::string() };
	if (Unstick == "switch_target" && (Target || PickupGoal))
	{
		if (PickupGoal)
		{
			BannedPickup = PickupGoal;
			BannedPickupUntil = Clock + BanSeconds;
		}
		else
		{
			BannedTarget = Target;
			BannedUntil = Clock + BanSeconds;
		}
		AnchorSince = Clock;
		bFollowingPath = false;
		Followed.Clear();
		ThinkTimer = 0.0f;
		if (Debug.bEnabled)
		{
			Note("SWITCH TARGET: no progress for a while, leaving this enemy for " + std::to_string(static_cast<int>(BanSeconds)) + " s");
		}
	}
	else if (Unstick == "escape")
	{
		EscapeSeconds = StuckEscapeDuration;
		GiveMove(*Player, AiQueries::RandomMove(Choices));
		StillSeconds = 0.0f;
		if (Debug.bEnabled)
		{
			Note("ESCAPE: random move " + std::string(MoveName(LastMove)));
		}
	}
	EscapeSeconds -= InDelta;

	BlockedTimer = Player->IsBlocked() ? BlockedTimer + InDelta : 0.0f;
	ThinkTimer -= InDelta;
	if (EscapeSeconds <= 0.0f && (ThinkTimer <= 0.0f || BlockedTimer > Settings.GetStuckTime()))
	{
		Think();
		ThinkTimer = bFollowingPath ? std::min(Settings.GetThinkInterval(), PathThinkInterval) : Settings.GetThinkInterval();
		BlockedTimer = 0.0f;
	}

	// Something in the way (a brick wall, a wreck, a tank): shoot it. Unbreakable stone is left alone, the path goes around it.
	// A tank slides along a corner without ever being "blocked", so what stands right ahead is shot too.
	// A wall is not shot at leisure: whatever stands there may be gone in a moment (shot by the enemy, moved off). It is cleared when the way stays shut,
	// when an enemy is close (cover, or a way out) or when something other than a wall is in the way.
	FireAndUse(*Player, InDelta);
}

float PlayerBot::WeaponRange(const Vehicle& InPlayer) const
{
	if (InPlayer.GetActiveWeapon().BulletConfig.IsEmpty())
	{
		return 0.0f;
	}
	return GameContext::Get<ConfigReader>().GetConfig(InPlayer.GetActiveWeapon().BulletConfig).GetValueOr("range_tiles", 0.0f) * TileSize;
}

void PlayerBot::UpdateSituation(const Vehicle& InPlayer, const float InDelta)
{
	Situation Now;
	Now.HpShare = InPlayer.GetMaxHealth() > 0 ? static_cast<float>(InPlayer.GetHealth()) / InPlayer.GetMaxHealth() : 1.0f;
	Now.HpLost = std::max(0.0f, Danger.HpLost - InDelta / HpLostMemorySeconds);
	Now.ReloadLeft = InPlayer.GetReloadRemaining();
	Now.SpeedFactor = SpeedFactorOf(InPlayer);
	const model::Vec2f Position{ InPlayer.GetPosition() };
	const Vehicle* Nearest{ nullptr };
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
		{
		if (InTank.GetTeam() == InPlayer.GetTeam() || InTank.GetTeam() == ETeam::Neutral || InTank.IsDestroying() || !InTank.IsInWorld())
		{
			return;
		}
		const float Tiles{ InTank.GetPosition().DistanceTo(Position) / TileSize };
		Now.EnemiesAlive += 1.0f;
		Now.EnemiesNear += Tiles < DangerTiles ? 1.0f : 0.0f;
		if (Tiles < Now.NearestTiles)
		{
			Now.NearestTiles = Tiles;
			Nearest = &InTank;
		} });
	if (Nearest)
	{
		Now.NearestPosition = Nearest->GetPosition();
		Now.EnemySlowed = SpeedFactorOf(*Nearest) < 0.99f ? 1.0f : 0.0f;
		Now.Exposed = model::AiTactics::IsExposed(Position, Now.NearestPosition, Settings.GetAimTolerance()) ? 1.0f : 0.0f;
	}
	const float Radius{ InPlayer.GetCollisionRect().Size.X * 0.5f + TileSize * 0.25f };
	const float Body{ InPlayer.GetCollisionRect().Size.X * 0.5f };
	GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
		{
		if (InBullet.IsDestroying() || InBullet.GetTeam() == InPlayer.GetTeam() || !InBullet.IsInWorld())
		{
			return;
		}
		if (InBullet.IsLobbed() || InBullet.IsMine())
		{
			const model::Vec2f Centre{ InBullet.IsLobbed() ? InBullet.GetLanding() : InBullet.GetPosition() };
			// A quarter tile of margin, so the tank is out before the edge matters.
			if (Position.DistanceTo(Centre) < InBullet.GetBlastRadius() + Body + TileSize * 0.25f)
			{
				Now.bHazard = true;
				Now.HazardAway = Position - Centre;
			}
			return;
		}
		const float Seconds{ model::ShotSolver::ImpactSeconds(Position, Body, InBullet.GetPosition(), InBullet.GetVelocity()) };
		if (Seconds < 0.0f)
		{
			return;
		}
		const model::Vec2f Flight{ model::AiTactics::DodgeDirection(Position, InBullet.GetPosition(), InBullet.GetVelocity()) };
		const model::Vec2f& Velocity{ InBullet.GetVelocity() };
		const model::Vec2f Heading{ Velocity * (1.0f / Velocity.Length()) };
		float Wall{ Position.DistanceTo(InBullet.GetPosition()) };
		if (AiQueries::FindSolidFrom(InBullet.GetPosition(), Heading, Wall))
		{
			return;
		}
		Now.ShellsIncoming += 1.0f;
		if (Seconds >= Now.ImpactSeconds)
		{
			return;
		}
		Now.ImpactSeconds = Seconds;
		// Out of the lane: turn a quarter, then drive the rest of the body's width.
		const float Sideways{ std::max(0.0f, Body - std::fabs((Position - InBullet.GetPosition()).Cross(Heading))) };
		const float Speed{ InPlayer.GetSpeed() };
		Now.CanEscape = Speed > 0.0f && TurnSeconds(InPlayer, Flight) + Sideways / Speed < Seconds ? 1.0f : 0.0f;
		Now.BlockFacing = std::fabs(Heading.X) > std::fabs(Heading.Y) ? model::Vec2f(Heading.X > 0.0f ? -1.0f : 1.0f, 0.0f) : model::Vec2f(0.0f, Heading.Y > 0.0f ? -1.0f : 1.0f);
// Shells destroy each other when either one carries the clash flag; the player's own never does.
		Now.CanBlock = InBullet.Clashes() && IsBaseSafe(InPlayer, Now.BlockFacing) && std::max(TurnSeconds(InPlayer, Now.BlockFacing), InPlayer.GetReloadRemaining()) < Seconds ? 1.0f : 0.0f; });
	if (Nearest && Now.ImpactSeconds < 99.0f)
	{
		Now.CanKillFirst = InPlayer.GetDamage() >= Nearest->GetHealth() && AimAt(InPlayer, *Nearest).Seconds < Now.ImpactSeconds ? 1.0f : 0.0f;
	}
	bool bThreat{ false };
	GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
		{
		if (!bThreat && !InBullet.IsDestroying() && InBullet.GetTeam() != InPlayer.GetTeam() && InBullet.IsInWorld()
			&& model::AiTactics::IsThreat(Position, Radius, InBullet.GetPosition(), InBullet.GetVelocity(), ThreatLookahead))
		{
			bThreat = true;
			Now.DodgeAway = model::AiTactics::DodgeDirection(Position, InBullet.GetPosition(), InBullet.GetVelocity());
		} });
	Now.Threat = bThreat ? 1.0f : 0.0f;
	if (LastHealth >= 0 && InPlayer.GetHealth() < LastHealth && InPlayer.GetMaxHealth() > 0)
	{
		Now.HpLost = std::min(1.0f, Now.HpLost + static_cast<float>(LastHealth - InPlayer.GetHealth()) / InPlayer.GetMaxHealth());
		DamageTaken += LastHealth - InPlayer.GetHealth();
		++HitsTaken;
		char Text[200];
		std::snprintf(Text, sizeof(Text), "HIT: health %d -> %d of %d, %d enemies within %.0f tiles (nearest %.1f), bullet threat %s, exposed %s, move %s, decision %s",
			LastHealth, InPlayer.GetHealth(), InPlayer.GetMaxHealth(), static_cast<int>(Now.EnemiesNear), DangerTiles, Now.NearestTiles, Danger.Threat > 0.0f ? "yes" : "no", Now.Exposed > 0.0f ? "yes" : "no", MoveName(LastMove), MoveDecision.c_str());
		LastDamage = Text;
		if (Debug.bEnabled)
		{
			Note(Text);
		}
	}
	LastHealth = InPlayer.GetHealth();
	Danger = Now;
}

void PlayerBot::AddSituation(model::UtilityInputs& OutInputs) const
{
	OutInputs.Set("hp_share", Danger.HpShare);
	OutInputs.Set("hp_lost", Danger.HpLost);
	OutInputs.Set("enemies_near", Danger.EnemiesNear);
	OutInputs.Set("enemies_alive", Danger.EnemiesAlive);
	OutInputs.Set("nearest_tiles", Danger.NearestTiles);
	OutInputs.Set("threat", Danger.Threat);
	OutInputs.Set("exposed", Danger.Exposed);
	OutInputs.Set("reload_left", Danger.ReloadLeft);
	OutInputs.Set("impact_seconds", Danger.ImpactSeconds);
	OutInputs.Set("shells_incoming", Danger.ShellsIncoming);
	OutInputs.Set("can_escape", Danger.CanEscape);
	OutInputs.Set("can_block", Danger.CanBlock);
	OutInputs.Set("can_kill_first", Danger.CanKillFirst);
	OutInputs.Set("hit_now", TargetAim.Now);
	OutInputs.Set("hit_turn", TargetAim.Turned);
	OutInputs.Set("time_to_hit", TargetAim.Seconds);
	const Vehicle* const Shooter{ Driven ? Driven : AiQueries::FindPlayer() };
	OutInputs.Set("can_aim", TargetAim.Turned > 0.0f && Danger.ReloadLeft < 0.5f && Danger.ImpactSeconds > TargetAim.Seconds && (!Shooter || IsBaseSafe(*Shooter, TargetAim.Facing)) ? 1.0f : 0.0f);
	OutInputs.Set("speed_factor", Danger.SpeedFactor);
	OutInputs.Set("enemy_slowed", Danger.EnemySlowed);
	const Wall* const Base{ AiQueries::FindBase() };
	const Vehicle* const Own{ Base ? Driven ? Driven : AiQueries::FindPlayer() : nullptr };
	OutInputs.Set("base_exists", Base ? 1.0f : 0.0f);
	// Far away (99) without a base, so "close to the base" curves give nothing on such a level.
	OutInputs.Set("base_tiles", Own ? Own->GetPosition().DistanceTo(Base->GetPosition()) / TileSize : 99.0f);
}

ECommandType PlayerBot::SurvivalMove(const std::string& InDecision, const Vehicle& InPlayer) const
{
	if (InDecision == "dodge" && Danger.Threat > 0.0f)
	{
		return AiQueries::MoveAlongMajorAxis(Danger.DodgeAway);
	}
	if (InDecision == "cover" && Danger.EnemiesAlive > 0.0f)
	{
		return AiQueries::MoveAlongMajorAxis(model::AiTactics::SidestepDirection(InPlayer.GetPosition(), Danger.NearestPosition));
	}
	if (InDecision == "flee" && Danger.EnemiesAlive > 0.0f)
	{
		const model::Vec2f Away{ InPlayer.GetPosition() - Danger.NearestPosition };
		return InPlayer.IsBlocked() ? AiQueries::MoveAlongMinorAxis(Away) : AiQueries::MoveAlongMajorAxis(Away);
	}
	return ECommandType::Undefined;
}

void PlayerBot::ReportDeath()
{
	if (bDeathReported)
	{
		return;
	}
	bDeathReported = true;
	if (Debug.bEnabled)
	{
		Note(std::string("DEATH: the tank was destroyed at ") + std::to_string(static_cast<int>(Clock)) + " s. Last hit: " + (LastDamage.empty() ? "none" : LastDamage));
	}
}

const Vehicle* PlayerBot::FindTarget(const Vehicle& InPlayer) const
{
	const Vehicle* Best{ nullptr };
	const Vehicle* Banned{ nullptr };
	float BestScore{ 0.0f };
	const model::Vec2f& Direction{ InPlayer.GetDirection() };
	const Wall* const Base{ AiQueries::FindBase() };
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
		{
		if (InTank.GetTeam() == InPlayer.GetTeam() || InTank.GetTeam() == ETeam::Neutral || InTank.IsDestroying() || !InTank.IsInWorld())
		{
			return;
		}
		const model::Vec2f Delta{ InTank.GetPosition() - InPlayer.GetPosition() };
		model::UtilityInputs Inputs;
		Inputs.Set("distance_tiles", Delta.Length() / TileSize);
		Inputs.Set("is_current", &InTank == Target ? 1.0f : 0.0f);
		Inputs.Set("health_share", InTank.GetMaxHealth() > 0 ? static_cast<float>(InTank.GetHealth()) / InTank.GetMaxHealth() : 1.0f);
		Inputs.Set("in_line", Delta.Dot(Direction) > 0.0f && std::fabs(Delta.Cross(Direction)) < Settings.GetAimTolerance() ? 1.0f : 0.0f);
		Inputs.Set("base_enemy_tiles", Base ? InTank.GetPosition().DistanceTo(Base->GetPosition()) / TileSize : 99.0f);
		const Aim Shot{ AimAt(InPlayer, InTank) };
		Inputs.Set("hit_turn", Shot.Turned);
		Inputs.Set("time_to_hit", Shot.Seconds);
		Inputs.Set("target_crossing", InTank.IsRunning() && std::fabs(InTank.GetDirection().Cross(Delta)) > std::fabs(InTank.GetDirection().Dot(Delta)) ? 1.0f : 0.0f);
		const TArray<model::UtilityScore> Scores{ TargetTable.Score(Inputs) };
		const float Value{ Scores.IsEmpty() ? 0.0f : Scores[0].Score };
		const bool bBanned{ &InTank == BannedTarget && Clock < BannedUntil };
		if (bBanned)
		{
			Banned = &InTank;
		}
		else if (!Best || Value > BestScore)
		{
			Best = &InTank;
			BestScore = Value;
		} });
	// A banned enemy is still the target when it is the only one left.
	return Best ? Best : Banned;
}

void PlayerBot::SetMode(const EBotMode InMode)
{
	Mode = InMode;
	SimpleTimer = 0.0f;
}

void PlayerBot::UpdateSimple(Vehicle& InPlayer, const float InDelta)
{
	constexpr float PatrolSeconds{ 2.0f };
	constexpr float RushThinkSeconds{ 0.3f };
	SimpleTimer -= InDelta;
	if (Mode == EBotMode::Patrol)
	{
		if (SimpleTimer <= 0.0f || InPlayer.IsBlocked())
		{
			bPatrolRight = !bPatrolRight;
			GiveMove(InPlayer, bPatrolRight ? ECommandType::MoveRight : ECommandType::MoveLeft);
			SimpleTimer = PatrolSeconds;
		}
		return;
	}
	if (SimpleTimer <= 0.0f)
	{
		const Vehicle* const Enemy = AiQueries::FindNearestEnemy(InPlayer.GetPosition());
		if (Enemy)
		{
			GiveMove(InPlayer, AiQueries::MoveAlongMajorAxis(Enemy->GetPosition() - InPlayer.GetPosition()));
		}
		SimpleTimer = RushThinkSeconds;
	}
	InPlayer.Control(ECommandType::Shoot);
}

void PlayerBot::FireAndUse(Vehicle& InPlayer, const float InDelta)
{
	// Stopped in front of a wall (the move says "stop", the tank never counts as blocked): that is waiting for the wall too, or nothing would ever clear it.
	const bool bWallAhead{ InPlayer.IsBlocked() || AiQueries::FindBreakableAhead(InPlayer, TileSize * 1.5f) };
	WallWaitSeconds = InPlayer.IsBlocked() || (bWallAhead && StandSeconds > 0.0f) ? WallWaitSeconds + InDelta : 0.0f;
	const Vehicle* const Enemy = AiQueries::FindNearestEnemy(InPlayer.GetPosition());
	const model::Vec2f Delta{ Enemy ? Enemy->GetPosition() - InPlayer.GetPosition() : model::Vec2f() };
	const model::Vec2f& Direction{ InPlayer.GetDirection() };
	const float Lateral{ std::fabs(Delta.Cross(Direction)) };
	// An enemy right in the way is shot even when it is not lined up well enough for a long shot.
	const bool bInTheWay{ Delta.Length() < TileSize * 2.0f && Lateral < TileSize * 0.6f };

	model::UtilityInputs Inputs;
	Inputs.Set("wall_ahead", bWallAhead ? 1.0f : 0.0f);
	Inputs.Set("not_shielded", AiQueries::IsShieldedAhead(InPlayer, TileSize * 2.0f) ? 0.0f : 1.0f);
	Inputs.Set("enemy_tiles", Enemy ? Delta.Length() / TileSize : 99.0f);
	Inputs.Set("blocked_seconds", WallWaitSeconds);
	Inputs.Set("still_seconds", StillSeconds);
	Inputs.Set("enemy_ahead", Enemy && Delta.Dot(Direction) > 0.0f ? 1.0f : 0.0f);
	Inputs.Set("enemy_aligned", Enemy && (bInTheWay || Lateral < Settings.GetAimTolerance()) ? 1.0f : 0.0f);
	Inputs.Set("enemy_clear", Enemy && !AiQueries::IsShieldedAhead(InPlayer, Delta.Length()) ? 1.0f : 0.0f);
	Inputs.Set("base_safe", IsBaseSafe(InPlayer, Direction) ? 1.0f : 0.0f);
	// The tank may have turned since the last think.
	TargetAim = Enemy ? AimAt(InPlayer, *Enemy) : Aim{};
	AddSituation(Inputs);

	const std::string Decided{ DecisionTable.Choose(Inputs, WallDecision, DecisionTable.GetStickiness(WallStickiness)) };
	Trace("fire", DecisionTable, Inputs, Decided, InPlayer);
	const bool bDecisionChanged{ Decided != WallDecision };
	WallDecision = Decided;
	if (Debug.bEnabled && (Inputs.Get("wall_ahead") > 0.0f || Decided == "shoot_enemy") && (bDecisionChanged || Clock - LastWallNote > WallNoteInterval))
	{
		LastWallNote = Clock;
		char Numbers[80];
		std::snprintf(Numbers, sizeof(Numbers), "enemy %.1f tiles, blocked %.1f s%s", Inputs.Get("enemy_tiles"), Inputs.Get("blocked_seconds"), Inputs.Get("not_shielded") > 0.0f ? "" : ", shielded");
		Note(std::string("fire: ") + DecisionTable.Explain(Inputs) + " (" + Numbers + ")");
	}
	// A shell into stone in front of the enemy only empties the magazine.
	// Lobbed and dropped shells do not care, and a gun that breaks stone may fire at it.
	const WeaponDef& Weapon{ InPlayer.GetActiveWeapon() };
	const bool bIntoStone{ !Weapon.bLobbed && !Weapon.bDropsBehind && AiQueries::IsShieldedAhead(InPlayer, Enemy ? Delta.Length() : TileSize * 2.0f) };
	if ((Decided == "shoot_wall" || Decided == "shoot_enemy") && !bIntoStone && InPlayer.Control(ECommandType::Shoot))
	{
		++ShotsFired;
	}
	if (AbilityTable.Choose(Inputs) == "use_ability")
	{
		InPlayer.Control(ECommandType::UseAbility);
	}
}

void PlayerBot::ChooseWeapon(Vehicle& InPlayer)
{
	const bool bUsesAmmo{ InPlayer.GetActiveWeapon().bUsesAmmo };
	model::UtilityInputs Inputs;
	Inputs.Set("out_of_shells", bUsesAmmo && !InPlayer.CanFireActiveWeapon() ? 1.0f : 0.0f);
	Inputs.Set("shells_back", !bUsesAmmo && InPlayer.GetAmmo() > 0 ? 1.0f : 0.0f);
	if (WeaponTable.Choose(Inputs) == "switch_weapon")
	{
		InPlayer.Control(ECommandType::SwitchWeapon);
	}
	if (!InPlayer.GetActiveWeapon().bUsesAmmo)
	{
		bUsedFreeWeapon = true;
	}
}

bool PlayerBot::HasUsedFreeWeapon() const
{
	return bUsedFreeWeapon;
}

ECommandType PlayerBot::GetLastMove() const
{
	return LastMove;
}

const PlayerBotSettings& PlayerBot::GetSettings() const
{
	return Settings;
}

void PlayerBot::SetSettings(const PlayerBotSettings& InSettings)
{
	Settings = InSettings;
}

void PlayerBot::Think()
{
	Vehicle* Player{ Driven ? Driven : FindDrivablePlayer() };
	if (!Player)
	{
		return;
	}

	const Vehicle* Enemy{ FindTarget(*Player) };
	Target = Enemy;
	TargetAim = Enemy ? AimAt(*Player, *Enemy) : Aim{};
	// A pickup worth the detour (low health and a repair, no shells and ammo) is driven to like an enemy: a wreck lying on it is shot away on the path.
	const Pickup* const Goal = ChoosePickup(*Player, Enemy);
	if (Goal != PickupGoal && Debug.bEnabled)
	{
		Note(Goal ? "PICKUP: heading for a bonus at (" + std::to_string(static_cast<int>(Goal->GetPosition().X / TileSize)) + "," + std::to_string(static_cast<int>(Goal->GetPosition().Y / TileSize)) + ")" : "PICKUP: none worth it");
	}
	PickupGoal = Goal;
	const ECommandType Move{ Goal	 ? ChooseMoveTowards(*Player, Goal->GetPosition() - Player->GetPosition())
							 : Enemy ? ChooseMoveTowards(*Player, Enemy->GetPosition() - Player->GetPosition())
									 : ChooseMoveWithoutEnemies(*Player) };
	if (Enemy && MoveDecision == "aim" && TargetAim.Turned > 0.0f)
	{
		TurnAndShoot(*Player, TargetAim.Facing);
	}
	else if (MoveDecision == "block" && Danger.CanBlock > 0.0f)
	{
		TurnAndShoot(*Player, Danger.BlockFacing);
	}
	else
	{
		GiveMove(*Player, Move);
	}
	// A blast or a mine is not a matter of weights: get out first.
	if (Danger.bHazard)
	{
		GiveMove(*Player, Player->IsBlocked() ? AiQueries::MoveAlongMinorAxis(Danger.HazardAway) : AiQueries::MoveAlongMajorAxis(Danger.HazardAway));
	}
	if (Debug.bEnabled)
	{
		const model::Vec2f EnemyPosition{ Enemy ? Enemy->GetPosition() : model::Vec2f() };
		RecordThought(*Player, Enemy ? &EnemyPosition : nullptr, Move);
	}
}

const Pickup* PlayerBot::ChoosePickup(const Vehicle& InPlayer, const Vehicle* const InEnemy)
{
	// Pickups are collected by the player's team only; a bot driving an enemy has nothing to fetch.
	if (Driven || PickupTable.GetActions().IsEmpty())
	{
		return nullptr;
	}
	const float HealthShare{ InPlayer.GetMaxHealth() > 0 ? static_cast<float>(InPlayer.GetHealth()) / InPlayer.GetMaxHealth() : 1.0f };
	const float AmmoShare{ InPlayer.GetMaxAmmo() > 0 ? static_cast<float>(InPlayer.GetAmmo()) / InPlayer.GetMaxAmmo() : 1.0f };
	const float EnemyTiles{ InEnemy ? InEnemy->GetPosition().DistanceTo(InPlayer.GetPosition()) / TileSize : 99.0f };
	const Pickup* Best{ nullptr };
	float BestScore{ 0.0f };
	model::UtilityInputs BestInputs;
	const model::GridPath Grid{ AiQueries::BuildPathGrid(InPlayer) };
	GameContext::Get<ObjectsFactory>().ForEachObject<Pickup>([&](Pickup& InPickup)
		{
		if (InPickup.IsDestroying() || !InPickup.IsInWorld())
		{
			return;
		}
		// Under unbreakable stone or water, or a bonus the bot just got stuck on: nothing to drive to.
		const bool bBanned{ &InPickup == BannedPickup && Clock < BannedPickupUntil };
		if (bBanned || Grid.Get(AiQueries::CellAt(InPlayer, InPickup.GetPosition())) == model::CellPass::Blocked)
		{
			return;
		}
		bool bUnderWreck{ false };
		GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&](Wall& InWall)
			{
			if (!bUnderWreck && !InWall.IsDestroying() && InWall.IsDestroyable() && InWall.GetCollisionRect().Contains(InPickup.GetPosition()))
			{
				bUnderWreck = true;
			}
		});
		model::UtilityInputs Inputs;
		Inputs.Set("distance_tiles", InPickup.GetPosition().DistanceTo(InPlayer.GetPosition()) / TileSize);
		Inputs.Set("hp_missing", 1.0f - HealthShare);
		Inputs.Set("ammo_missing", 1.0f - AmmoShare);
		Inputs.Set("is_repair", InPickup.GetBonusKind() == EBonusType::Repair ? 1.0f : 0.0f);
		Inputs.Set("is_ammo", InPickup.GetBonusKind() == EBonusType::Ammo ? 1.0f : 0.0f);
		Inputs.Set("is_buff", InPickup.GetBonusKind() == EBonusType::Buff ? 1.0f : 0.0f);
		Inputs.Set("is_coins", InPickup.GetBonusKind() == EBonusType::Coins ? 1.0f : 0.0f);
		Inputs.Set("seconds_left", InPickup.GetSecondsLeft());
		Inputs.Set("enemy_tiles", EnemyTiles);
		Inputs.Set("under_wreck", bUnderWreck ? 1.0f : 0.0f);
		Inputs.Set("is_current", &InPickup == PickupGoal ? 1.0f : 0.0f);
		Inputs.Set("repair_value", Inputs.Get("is_repair") * Inputs.Get("hp_missing"));
		Inputs.Set("ammo_value", Inputs.Get("is_ammo") * Inputs.Get("ammo_missing"));
		AddSituation(Inputs);
		const std::string Chosen{ PickupTable.Choose(Inputs) };
		if (Chosen != "go_pickup")
		{
			return;
		}
		for (const model::UtilityScore& Score : PickupTable.Score(Inputs))
		{
			if (Score.Id == "go_pickup" && (!Best || Score.Score > BestScore))
			{
				Best = &InPickup;
				BestScore = Score.Score;
				BestInputs = Inputs;
			}
		} });
	if (Best)
	{
		Trace("pickup", PickupTable, BestInputs, "go_pickup", InPlayer);
	}
	return Best;
}

void PlayerBot::SetDebug(const bool bInEnabled)
{
	Debug.bEnabled = bInEnabled;
	if (!bInEnabled)
	{
		Debug.Path.Clear();
		Debug.Cells.Clear();
		Debug.Log.Clear();
	}
}

std::string PlayerBot::FileStem()
{
	if (Stem.empty())
	{
		static int Counter{ 0 };
		const std::time_t Now{ std::time(nullptr) };
		char Name[32];
		std::strftime(Name, sizeof(Name), "bot_%Y%m%d_%H%M%S", std::localtime(&Now));
		Stem = std::string(Name) + "_" + std::to_string(++Counter);
	}
	return Stem;
}

// One JSON line per decision (the choice changed, or a second went by): the situation, every action's score and what was chosen, for tuning the tables from a run.
void PlayerBot::Trace(const char* const InKind, const model::UtilityTable& InTable, const model::UtilityInputs& InInputs, const std::string& InChosen, const Vehicle& InPlayer)
{
	if (!Debug.bEnabled)
	{
		return;
	}
	for (const std::string& Missing : InTable.FindMissingInputs(InInputs))
	{
		const std::string Tag{ std::string(InKind) + "." + Missing };
		if (std::find(ReportedMissing.begin(), ReportedMissing.end(), Tag) == ReportedMissing.end())
		{
			ReportedMissing.PushBack(Tag);
			Note("TABLE WARNING: the " + std::string(InKind) + " table reads input '" + Missing + "' that the bot never sets (it reads as 0)");
		}
	}
	const std::string Key{ std::string(InKind) + ":" + InChosen };
	if (Key == LastTraceKey && Clock - LastTraceClock < 1.0f)
	{
		return;
	}
	LastTraceKey = Key;
	LastTraceClock = Clock;
	if (!TraceFile)
	{
		TraceFile = std::fopen((FileStem() + ".jsonl").c_str(), "w");
	}
	if (!TraceFile)
	{
		return;
	}
	std::fprintf(TraceFile, "{\"t\":%.2f,\"kind\":\"%s\",\"chosen\":\"%s\",\"pos\":[%.0f,%.0f],\"dir\":[%.0f,%.0f],\"hp\":%d,\"blocked\":%d,\"shots\":%d,\"inputs\":{", Clock, InKind, InChosen.c_str(), InPlayer.GetPosition().X, InPlayer.GetPosition().Y, InPlayer.GetDirection().X, InPlayer.GetDirection().Y, InPlayer.GetHealth(), InPlayer.IsBlocked() ? 1 : 0, ShotsFired);
	bool bFirst{ true };
	for (const auto& Entry : InInputs.GetValues())
	{
		std::fprintf(TraceFile, "%s\"%s\":%.2f", bFirst ? "" : ",", Entry.first.c_str(), Entry.second);
		bFirst = false;
	}
	std::fprintf(TraceFile, "},\"scores\":{");
	bFirst = true;
	for (const model::UtilityScore& Score : InTable.Score(InInputs))
	{
		std::fprintf(TraceFile, "%s\"%s\":%s", bFirst ? "" : ",", Score.Id.c_str(), Score.bAllowed ? std::to_string(Score.Score).c_str() : "null");
		bFirst = false;
	}
	std::fprintf(TraceFile, "}}\n");
	std::fflush(TraceFile);
}

void PlayerBot::Note(const std::string& InLine)
{
	// The file keeps every decision of the fight with a wall-clock stamp; the screen keeps the last few, a repeat only raises a counter.
	if (!LogFile)
	{
		LogFile = std::fopen((FileStem() + ".log").c_str(), "w");
	}
	const std::time_t Now{ std::time(nullptr) };
	char Wall[16];
	std::strftime(Wall, sizeof(Wall), "%H:%M:%S", std::localtime(&Now));
	char Stamp[32];
	std::snprintf(Stamp, sizeof(Stamp), "%s %6.2f ", Wall, Clock);
	if (LogFile && InLine != LastNote)
	{
		std::fprintf(LogFile, "%s%s\n", Stamp, InLine.c_str());
		std::fflush(LogFile);
	}

	if (!Debug.Log.IsEmpty() && InLine == LastNote)
	{
		++LastNoteCount;
		Debug.Log[Debug.Log.Size() - 1] = std::string(Stamp) + InLine + " x" + std::to_string(LastNoteCount);
		return;
	}
	LastNote = InLine;
	LastNoteCount = 1;
	Debug.Log.PushBack(std::string(Stamp) + InLine);
	while (Debug.Log.Size() > 10)
	{
		Debug.Log.RemoveAt(0);
	}
}

void PlayerBot::RecordThought(const Vehicle& InPlayer, const model::Vec2f* const InEnemy, const ECommandType InMove)
{
	Debug.Path.Clear();
	Debug.Cells.Clear();
	const model::GridPath Grid{ AiQueries::BuildPathGrid(InPlayer) };
	for (int Y = 0; Y < Grid.GetHeight(); ++Y)
	{
		for (int X = 0; X < Grid.GetWidth(); ++X)
		{
			const model::GridCell Cell{ X, Y };
			if (Grid.Get(Cell) != model::CellPass::Open)
			{
				Debug.Cells.PushBack({ Cell, Grid.Get(Cell) });
			}
		}
	}
	std::string Line{ "move " + std::string(MoveName(InMove)) };
	if (InEnemy)
	{
		Debug.Target = *InEnemy;
		Debug.Path = Followed.IsEmpty() ? AiQueries::FindPath(InPlayer, *InEnemy, PathBreakCost) : Followed;
		Line += " -> enemy (" + std::to_string(static_cast<int>(InEnemy->X / TileSize)) + "," + std::to_string(static_cast<int>(InEnemy->Y / TileSize)) + ") path " + std::to_string(Debug.Path.Size());
	}
	float SolidDistance{ 0.0f };
	const Wall* const Solid = AiQueries::FindSolidAhead(InPlayer, TileSize * 3.0f, SolidDistance);
	if (Solid)
	{
		Line += std::string(" | ahead ") + (Solid->IsDestroyable() ? "breakable" : "STONE") + " " + std::to_string(static_cast<int>(SolidDistance)) + "px";
	}
	if (InPlayer.IsBlocked())
	{
		Line += " | blocked";
	}
	if (AiQueries::IsShieldedAhead(InPlayer, TileSize * 3.0f))
	{
		Line += " | shielded";
	}
	if (!MoveWhy.empty())
	{
		Line += " | " + MoveDecision + ": " + MoveWhy;
	}
	Debug.Summary = Line;
	Note(Line);
}

const TArray<model::GridCell>& PlayerBot::FollowedPath(const Vehicle& InPlayer, const model::Vec2f& InTarget)
{
	// A fresh path every think flips between two routes of about the same cost as the tank moves; keep the one being followed while it still leads to the target.
	const model::GridCell Here{ AiQueries::CellAt(InPlayer, InPlayer.GetPosition()) };
	const model::GridCell Goal{ AiQueries::CellAt(InPlayer, InTarget) };
	bool bKept{ false };
	if (!Followed.IsEmpty() && Clock - FollowedSince < MaxFollowSeconds)
	{
		const model::GridCell End{ Followed.Back() };
		if (std::abs(End.X - Goal.X) + std::abs(End.Y - Goal.Y) <= 2)
		{
			for (size_t Index = 0; Index < Followed.Size(); ++Index)
			{
				if (Followed[Index].X == Here.X && Followed[Index].Y == Here.Y)
				{
					for (size_t Removed = 0; Removed <= Index; ++Removed)
					{
						Followed.RemoveAt(0);
					}
					bKept = !Followed.IsEmpty();
					break;
				}
			}
			if (!bKept && Followed.Front().X - Here.X >= -1 && Followed.Front().X - Here.X <= 1 && Followed.Front().Y - Here.Y >= -1 && Followed.Front().Y - Here.Y <= 1
				&& (Followed.Front().X == Here.X || Followed.Front().Y == Here.Y))
			{
				bKept = true;
			}
		}
	}
	if (!bKept)
	{
		Followed = AiQueries::FindPath(InPlayer, InTarget, PathBreakCost);
		FollowedSince = Clock;
	}
	return Followed;
}

ECommandType PlayerBot::ChooseMoveWithoutEnemies(const Vehicle& InPlayer)
{
	// Back off towards the home row, so the bot never sits on a spawn point (an occupied spawn point sends nobody).
	const bool bAtHome{ !InPlayer.HasBounds() || InPlayer.GetPosition().Y < InPlayer.GetBounds().GetMinY() + Settings.GetHomeHeight() };
	model::UtilityInputs Inputs;
	Inputs.Set("no_enemy", 1.0f);
	Inputs.Set("at_home", bAtHome ? 1.0f : 0.0f);
	Inputs.Set("blocked", InPlayer.IsBlocked() ? 1.0f : 0.0f);
	AddSituation(Inputs);
	// The enemy-side inputs of the same table: explicitly 0 here, so a missing name in the table is a real typo.
	for (const char* const Unused : { "has_enemy", "path_available", "shielded", "following_path", "lined_up", "hold_possible", "hold_ok", "hold_break" })
	{
		Inputs.Set(Unused, 0.0f);
	}
	MoveDecision = MoveTable.Choose(Inputs, MoveDecision, MoveTable.GetStickiness(MoveStickiness));
	Inputs.Set("still_seconds", StillSeconds);
	Inputs.Set("wander_seconds", Clock - AnchorSince);
	Trace("move", MoveTable, Inputs, MoveDecision, InPlayer);
	const ECommandType Survival{ SurvivalMove(MoveDecision, InPlayer) };
	if (Survival != ECommandType::Undefined)
	{
		return Survival;
	}
	return MoveDecision == "retreat" ? ECommandType::MoveBack : ECommandType::Stop;
}

ECommandType PlayerBot::ChooseMoveTowards(const Vehicle& InPlayer, const model::Vec2f& InDelta)
{
	const ECommandType AlongPath{ AiQueries::StepAlongPath(InPlayer, FollowedPath(InPlayer, InPlayer.GetPosition() + InDelta), true, LastMove) };
	const float AimTolerance{ Settings.GetAimTolerance() };
	const bool bLinedUpVertically{ std::fabs(InDelta.X) < AimTolerance };
	const bool bLinedUpHorizontally{ std::fabs(InDelta.Y) < AimTolerance };
	const bool bBlocked{ InPlayer.IsBlocked() };
	const bool bShielded{ AiQueries::IsShieldedAhead(InPlayer, InDelta.Length()) };
	if (bBlocked || (bShielded && (bLinedUpVertically || bLinedUpHorizontally)))
	{
		bFollowingPath = true;
	}
	else if (!bShielded && bLinedUpVertically != bLinedUpHorizontally)
	{
		bFollowingPath = false;
	}

	const model::Vec2f Wanted{ AxisTowards(InDelta, bLinedUpVertically) };
	const bool bFacesEnemy{ InPlayer.GetDirection().Dot(Wanted) > Settings.GetFacingAlignment() };
	const bool bLinedUp{ bLinedUpVertically || bLinedUpHorizontally };
	// Holding while shots land is fine; holding for ever beside an enemy that does not die (or cannot be hit) is a deadlock, so closing in is let in now and then.
	// Shots that fall short (a gun with a limited range) cannot hurt an enemy farther away: holding there is waiting for nothing.
	const float Range{ WeaponRange(InPlayer) };
	const float HoldLimit{ Range > 0.0f ? std::min(Settings.GetHoldDistance(), Range - TileSize * 0.5f) : Settings.GetHoldDistance() };
	const bool bHoldPossible{ !bBlocked && bLinedUp && !bShielded && bFacesEnemy && InDelta.Length() < HoldLimit };
	HoldThinks = bHoldPossible ? (HoldThinks > MaxHoldThinks + HoldBreakThinks ? 0 : HoldThinks + 1) : 0;

	model::UtilityInputs Inputs;
	Inputs.Set("has_enemy", 1.0f);
	Inputs.Set("path_available", AlongPath != ECommandType::Undefined ? 1.0f : 0.0f);
	Inputs.Set("blocked", bBlocked ? 1.0f : 0.0f);
	Inputs.Set("shielded", bShielded && bLinedUp ? 1.0f : 0.0f);
	Inputs.Set("following_path", bFollowingPath && !bLinedUp ? 1.0f : 0.0f);
	Inputs.Set("lined_up", bLinedUp ? 1.0f : 0.0f);
	Inputs.Set("hold_possible", bHoldPossible ? 1.0f : 0.0f);
	Inputs.Set("hold_ok", HoldThinks <= MaxHoldThinks ? 1.0f : 0.0f);
	Inputs.Set("hold_break", bHoldPossible && HoldThinks > MaxHoldThinks ? 1.0f : 0.0f);
	Inputs.Set("no_enemy", 0.0f);
	Inputs.Set("at_home", 0.0f);
	AddSituation(Inputs);

	MoveDecision = MoveTable.Choose(Inputs, MoveDecision, MoveTable.GetStickiness(MoveStickiness));
	// Not used by the table, but written to the trace: where the enemy is (tiles from the bot), how long the path is, how long the bot has not moved or stayed around.
	Inputs.Set("enemy_dx", InDelta.X / TileSize);
	Inputs.Set("enemy_dy", InDelta.Y / TileSize);
	Inputs.Set("path_len", static_cast<float>(Followed.Size()));
	Inputs.Set("still_seconds", StillSeconds);
	Inputs.Set("wander_seconds", Clock - AnchorSince);
	Trace("move", MoveTable, Inputs, MoveDecision, InPlayer);
	if (Debug.bEnabled)
	{
		MoveWhy = MoveTable.Explain(Inputs);
	}
	const ECommandType Survival{ SurvivalMove(MoveDecision, InPlayer) };
	if (Survival != ECommandType::Undefined)
	{
		return Survival;
	}
	if (MoveDecision == "path")
	{
		return AlongPath;
	}
	if (MoveDecision == "random")
	{
		return AiQueries::RandomMove(Choices);
	}
	if (MoveDecision == "hold")
	{
		return ECommandType::Stop;
	}
	if (MoveDecision == "align" || !bLinedUp)
	{
		const ECommandType Aligning{ AiQueries::MoveAlongMinorAxis(InDelta) };
		const float Across{ std::fabs(InDelta.X) > std::fabs(InDelta.Y) ? 0.0f : 1.0f };
		const model::Vec2f Way{ Across * (InDelta.X > 0.0f ? 1.0f : -1.0f), (1.0f - Across) * (InDelta.Y > 0.0f ? 1.0f : -1.0f) };
		// Lining up must not drive into stone: it never gives way, the path goes around it.
		float Ahead{ TileSize };
		const Wall* const Solid{ AiQueries::FindSolidFrom(InPlayer.GetPosition(), Way, Ahead) };
		return Solid && !Solid->IsDestroyable() && AlongPath != ECommandType::Undefined ? AlongPath : Aligning;
	}
	return bLinedUpVertically
			   ? (InDelta.Y > 0.0f ? ECommandType::MoveForward : ECommandType::MoveBack)
			   : (InDelta.X > 0.0f ? ECommandType::MoveRight : ECommandType::MoveLeft);
}

void PlayerBot::Halt()
{
	Vehicle* const Player = Driven ? Driven : FindDrivablePlayer();
	if (Player && !Player->IsDestroying() && LastMove != ECommandType::Stop)
	{
		GiveMove(*Player, ECommandType::Stop);
	}
	ThinkTimer = 0.0f;
}

PlayerBot::Aim PlayerBot::AimAt(const Vehicle& InPlayer, const Vehicle& InEnemy)
{
	Aim Best;
	// Mortars and mines do not fly straight: nothing to solve for them.
	const WeaponDef& Weapon{ InPlayer.GetActiveWeapon() };
	if (Weapon.BulletConfig.IsEmpty() || Weapon.bLobbed || Weapon.bDropsBehind)
	{
		return Best;
	}
	const model::IConfigNode& Bullet{ GameContext::Get<ConfigReader>().GetConfig(InPlayer.GetActiveWeapon().BulletConfig) };
	model::ShotQuery Query;
	Query.Shooter = InPlayer.GetPosition();
	Query.Target = InEnemy.GetPosition();
	Query.TargetVelocity = InEnemy.IsRunning() ? InEnemy.GetDirection() * InEnemy.GetSpeed() : model::Vec2f();
	Query.ReloadSeconds = InPlayer.GetReloadRemaining();
	// The muzzle of Vehicle::SpawnVolley.
	Query.Muzzle = TileSize * 0.6f;
	Query.ShellSpeed = Bullet.GetValueOr("speed", 0.0f) * InPlayer.GetBulletSpeedScale();
	Query.HalfWidth = InEnemy.GetCollisionRect().Size.X * 0.5f;
	const float Range{ Bullet.GetValueOr("range_tiles", 0.0f) * TileSize };
	for (const model::Vec2f& Facing : { model::Vec2f(0.0f, 1.0f), model::Vec2f(1.0f, 0.0f), model::Vec2f(0.0f, -1.0f), model::Vec2f(-1.0f, 0.0f) })
	{
		const float Alignment{ Facing.Dot(InPlayer.GetDirection()) };
		Query.Direction = Facing;
		Query.TurnSeconds = TurnSeconds(InPlayer, Facing);
		const model::ShotSolution Shot{ model::ShotSolver::Solve(Query) };
		// A shell fades at its range (0 is unlimited).
		if (!Shot.bHits || (Range > 0.0f && Query.ShellSpeed * std::max(0.0f, Shot.Seconds - std::max(Query.TurnSeconds, Query.ReloadSeconds)) > Range))
		{
			continue;
		}
		float Wall{ std::fabs((Query.Target - Query.Shooter).Dot(Facing)) - Query.HalfWidth };
		if (AiQueries::FindSolidFrom(Query.Shooter, Facing, Wall))
		{
			continue;
		}
		const float Chance{ 1.0f - 0.5f * Shot.Miss / Query.HalfWidth };
		if (Alignment > 0.5f)
		{
			Best.Now = Chance;
		}
		if (Chance > Best.Turned)
		{
			Best.Turned = Chance;
			Best.Seconds = Shot.Seconds;
			Best.Facing = Facing;
		}
	}
	return Best;
}

void PlayerBot::TurnAndShoot(Vehicle& InPlayer, const model::Vec2f& InFacing)
{
	if (InFacing.Dot(InPlayer.GetDirection()) < 0.5f)
	{
		// A move starts the turn, the stop after it keeps the tank from driving off.
		GiveMove(InPlayer, AiQueries::MoveAlongMajorAxis(InFacing));
	}
	GiveMove(InPlayer, ECommandType::Stop);
	if (IsBaseSafe(InPlayer, InFacing) && InPlayer.Control(ECommandType::Shoot))
	{
		++ShotsFired;
	}
}

float PlayerBot::TurnSeconds(const Vehicle& InPlayer, const model::Vec2f& InFacing)
{
	const float Alignment{ InFacing.Dot(InPlayer.GetDirection()) };
	return Alignment > 0.5f ? 0.0f : InPlayer.GetTurnTime() * (Alignment < -0.5f ? 2.0f : 1.0f);
}

bool PlayerBot::IsBaseSafe(const Vehicle& InPlayer, const model::Vec2f& InFacing)
{
	// Only the base's own side minds it: a boss driven by the bot shoots as it likes.
	const Wall* const Base{ InPlayer.GetTeam() == ETeam::Player ? AiQueries::FindBase() : nullptr };
	float Distance{ TileSize * 6.0f };
	return !Base || !AiQueries::FindSolidFrom(InPlayer.GetPosition(), InFacing, Distance)
		   || (InPlayer.GetPosition() + InFacing * Distance).DistanceTo(Base->GetPosition()) > TileSize * 2.5f;
}

void PlayerBot::GiveMove(Vehicle& InPlayer, const ECommandType InMove)
{
	LastMove = InMove;
	InPlayer.OnCommandReceived(GameCommand(InMove));
}

} // namespace game
