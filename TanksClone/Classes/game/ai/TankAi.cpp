#include "game/ai/TankAi.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettingsLoader.h"
#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "game/control/GameCommand.h"
#include "game/ObjectsFactory.h"
#include "game/objects/Pickup.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "model/ai/AiTactics.h"
#include "model/base/Random.h"
#include "templates/TContainers.h"
#include "model/base/MathTypes.h"
#include "core/ObjectEnums.h"

namespace game
{

namespace
{
	// The facing is a unit axis vector: a component above this means the tank faces along that axis.
	constexpr float AxisThreshold{ 0.5f };

	bool IsVerticalMove(const ECommandType InCommand)
	{
		return InCommand == ECommandType::MoveForward || InCommand == ECommandType::MoveBack;
	}

	bool IsHorizontalMove(const ECommandType InCommand)
	{
		return InCommand == ECommandType::MoveLeft || InCommand == ECommandType::MoveRight;
	}

	bool RollChance(const float InChance)
	{
		return model::GameRandom().Chance(InChance);
	}
}

TankAi::TankAi(Vehicle& InOwner, const EAiType InType)
	: Owner(InOwner)
	, Type(InType)
	, Settings(AiSettingsLoader::LoadTankAi(InType))
	, TacticTable(AiSettingsLoader::LoadEnemyTacticTable())
	, FireTable(AiSettingsLoader::LoadEnemyFireTable())
	, ReflexTable(AiSettingsLoader::LoadEnemyReflexTable())
	, MoveModTable(AiSettingsLoader::LoadEnemyMoveModTable())
	, LastCommand(ECommandType::Undefined)
	, PendingCommand(ECommandType::Undefined)
	, FakeTurnReturn(ECommandType::Undefined)
	, Tactic(model::EAiTactic::Wander)
	, FakeTurnTactic(model::EAiTactic::Wander)
{
	Features.Apply(Settings.GetFeatures());
	Camp.Configure(Settings.GetCampRadius(), Settings.GetCampTime());
}

void TankAi::Update(const float InDelta)
{
	ThinkTimer -= InDelta;
	const Vehicle* const Player = AiQueries::FindVisiblePlayer(Owner);
	if (HasFeature(model::AiFeature::AntiCamp) && Player && Player->IsInWorld())
	{
		Camp.Update(Player->GetPosition(), InDelta);
	}
	if (ThinkTimer <= 0.0f)
	{
		ChooseDirection();
		ThinkTimer = model::GameRandom().Float(Settings.GetThinkIntervalMin(), Settings.GetThinkIntervalMax());
	}
	React(InDelta);
	UpdateFakeTurn(InDelta);
	ApplyPendingCommand(InDelta);
	TryToShoot(InDelta);

	if (RollChance(Settings.GetSecondaryAbilityRate() * InDelta))
	{
		Owner.UseSecondaryAbility();
	}
}

void TankAi::OnBlocked()
{
	ThinkTimer = 0.0f;
}

EAiType TankAi::GetType() const
{
	return Type;
}

const TankAiSettings& TankAi::GetSettings() const
{
	return Settings;
}

void TankAi::SetSettings(const TankAiSettings& InSettings)
{
	Settings = InSettings;
}

void TankAi::ScaleBehaviour(const float InThinkScale, const float InFireRateScale, const float InAimScale)
{
	const float Think{ std::max(0.05f, InThinkScale) };
	Settings.SetThinkInterval(Settings.GetThinkIntervalMin() * Think, Settings.GetThinkIntervalMax() * Think);
	Settings.SetRandomFireRate(Settings.GetRandomFireRate() * std::max(0.0f, InFireRateScale));
	Settings.SetAimTolerance(Settings.GetAimTolerance() * std::max(0.0f, InAimScale));
}

ECommandType TankAi::GetLastCommand() const
{
	return LastCommand;
}

ECommandType TankAi::GetPendingCommand() const
{
	return PendingCommand;
}

void TankAi::ChooseDirection()
{
	ECommandType Command{ AiQueries::RandomMove() };
	Tactic = model::EAiTactic::Wander;

	const Vehicle* Player{ AiQueries::FindVisiblePlayer(Owner) };
	const bool bCanFocus{ Settings.GetFocusOnPlayerChance() > 0.0f && Player && Player->IsInWorld() && Owner.IsInWorld() };
	const ECommandType GuardMove{ HasFeature(model::AiFeature::GuardDrops) ? GuardDropMove() : ECommandType::Undefined };
	const Wall* const ForcedBase = bLockedToBase && Owner.IsInWorld() ? AiQueries::FindBase() : nullptr;

	// The facts the tactic table scores; the rolls are made only where the tactic could still be reached, as before.
	model::UtilityInputs Inputs;
	Inputs.Set("forced_base", ForcedBase ? 1.0f : 0.0f);
	Inputs.Set("can_focus", bCanFocus ? 1.0f : 0.0f);
	Inputs.Set("retreat_feature", HasFeature(model::AiFeature::Retreat) ? 1.0f : 0.0f);
	Inputs.Set("should_retreat", model::AiTactics::ShouldRetreat(GetHealthShare(), Settings.GetRetreatHealth()) ? 1.0f : 0.0f);
	Inputs.Set("guard_move", GuardMove != ECommandType::Undefined ? 1.0f : 0.0f);
	const Wall* const Base = !ForcedBase && GuardMove == ECommandType::Undefined && HasFeature(model::AiFeature::AttackBase) && !IsPlayerCamping() && Owner.IsInWorld()
									 && RollChance(Settings.GetBaseFocusChance())
								 ? AiQueries::FindBase()
								 : nullptr;
	Inputs.Set("base_roll", Base ? 1.0f : 0.0f);
	const bool bCamping{ IsPlayerCamping() };
	const bool bFocus{ bCanFocus && (bCamping || RollChance(Settings.GetFocusOnPlayerChance())) };
	bool bFlank{ false };
	if (bFocus)
	{
		bFlank = HasFeature(model::AiFeature::Flank) && RollChance(Settings.GetFlankChance());
		if (HasFeature(model::AiFeature::Group))
		{
			bFlank = !IsGroupPinner(Player->GetPosition());
		}
	}
	Inputs.Set("focus", bFocus ? 1.0f : 0.0f);
	Inputs.Set("camping", bCamping ? 1.0f : 0.0f);
	Inputs.Set("flank", bFlank ? 1.0f : 0.0f);
	Inputs.Set("group", HasFeature(model::AiFeature::Group) ? 1.0f : 0.0f);

	const std::string Chosen{ TacticTable.Choose(Inputs) };
	if (Chosen == "attack_base_forced")
	{
		Command = HeadFor(ForcedBase->GetPosition());
		Tactic = model::EAiTactic::AttackBase;
	}
	else if (Chosen == "retreat")
	{
		Command = AiQueries::MoveAlongMajorAxis(Owner.GetPosition() - Player->GetPosition());
		Tactic = model::EAiTactic::Retreat;
	}
	else if (Chosen == "guard_drop")
	{
		Command = GuardMove;
		Tactic = model::EAiTactic::GuardDrop;
	}
	else if (Chosen == "attack_base" && Base)
	{
		Command = HeadFor(Base->GetPosition());
		Tactic = model::EAiTactic::AttackBase;
	}
	else if (bFocus && (Chosen == "hunt_camper" || Chosen == "flank" || Chosen == "pin" || Chosen == "chase"))
	{
		Tactic = Chosen == "hunt_camper" ? model::EAiTactic::HuntCamper
				 : Chosen == "flank"	 ? model::EAiTactic::Flank
				 : Chosen == "pin"		 ? model::EAiTactic::Pin
										 : model::EAiTactic::Chase;
		Command = bFlank ? AiQueries::MoveAlongMinorAxis(Player->GetPosition() - Owner.GetPosition()) : HeadFor(Player->GetPosition());
	}

	model::UtilityInputs ModInputs;
	const bool bCanFake{ bCanFocus && HasFeature(model::AiFeature::FakeTurn) };
	ModInputs.Set("can_fake", bCanFake ? 1.0f : 0.0f);
	ModInputs.Set("fake_roll", bCanFake && RollChance(Settings.GetFakeTurnChance()) ? 1.0f : 0.0f);
	ModInputs.Set("repeat_blocked", Command == LastCommand && Owner.IsBlocked() ? 1.0f : 0.0f);
	const std::string Mod{ MoveModTable.Choose(ModInputs) };
	if (Mod == "fake_turn")
	{
		Command = FakeTurn(Command);
	}
	else if (Mod == "unblock")
	{
		Command = AiQueries::RandomMove();
	}

	LastCommand = Command;
	PendingCommand = Command;
	PendingTime = 0.0f;
}

ECommandType TankAi::HeadFor(const model::Vec2f& InTarget) const
{
	const ECommandType Command{ AiQueries::MoveAlongPath(Owner, InTarget, Settings.GetPathBreakCost()) };
	return Command != ECommandType::Undefined ? Command : AiQueries::MoveAlongMajorAxis(InTarget - Owner.GetPosition());
}

void TankAi::ApplyFeatures(const model::AiSwitches& InSwitches)
{
	Features.Apply(InSwitches);
}

bool TankAi::HasFeature(const model::AiFeature InFeature) const
{
	return Features.Has(InFeature);
}

model::EAiTactic TankAi::GetTactic() const
{
	return Tactic;
}

void TankAi::SetLockedToBase(const bool bInLocked)
{
	bLockedToBase = bInLocked;
}

void TankAi::ForceTactic(const model::EAiTactic InTactic)
{
	Tactic = InTactic;
}

bool TankAi::IsPlayerCamping() const
{
	return HasFeature(model::AiFeature::AntiCamp) && Camp.IsCamping();
}

ECommandType TankAi::GuardDropMove() const
{
	const model::Vec2f Position{ Owner.GetPosition() };
	const Pickup* Nearest{ nullptr };
	float NearestDistance{ Settings.GetGuardRange() };
	GameContext::Get<ObjectsFactory>().ForEachObject<Pickup>([&](Pickup& InPickup)
		{
		if (!InPickup.IsDestroying() && InPickup.IsInWorld())
		{
			const float Distance{ InPickup.GetPosition().DistanceTo(Position) };
			if (Distance < NearestDistance)
			{
				Nearest = &InPickup;
				NearestDistance = Distance;
			}
		} });
	if (!Nearest || NearestDistance <= Settings.GetGuardRadius())
	{
		return Nearest ? AiQueries::RandomMove() : ECommandType::Undefined;
	}
	return AiQueries::MoveAlongMajorAxis(Nearest->GetPosition() - Position);
}

bool TankAi::IsGroupPinner(const model::Vec2f& InPlayerPosition) const
{
	const float Own{ Owner.GetPosition().DistanceTo(InPlayerPosition) };
	TArray<float> Others;
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
		{
		if (&InTank != &Owner && !InTank.IsDestroying() && InTank.GetTeam() == Owner.GetTeam() && InTank.IsInWorld()
			&& InTank.GetAi() && InTank.GetAi()->HasFeature(model::AiFeature::Group))
		{
			Others.EmplaceBack(InTank.GetPosition().DistanceTo(InPlayerPosition));
		} });
	return model::AiTactics::IsClosest(Own, Others);
}

float TankAi::GetHealthShare() const
{
	return Owner.GetMaxHealth() > 0 ? static_cast<float>(Owner.GetHealth()) / Owner.GetMaxHealth() : 1.0f;
}

model::Vec2f TankAi::AimPoint(const Vehicle& InPlayer) const
{
	const model::Vec2f Target{ InPlayer.GetPosition() };
	if (!HasFeature(model::AiFeature::LeadShots) || !InPlayer.IsRunning() || Owner.GetActiveWeapon().BulletConfig.IsEmpty())
	{
		return Target;
	}
	const model::IConfigNode& BulletNode{ GameContext::Get<ConfigReader>().GetConfig(Owner.GetActiveWeapon().BulletConfig) };
	const float BulletSpeed{ BulletNode.GetValueOr("speed", 0.0f) * Owner.GetBulletSpeedScale() };
	const model::Vec2f Velocity{ InPlayer.GetDirection() * InPlayer.GetSpeed() };
	return model::AiTactics::LeadPoint(Owner.GetPosition(), Target, Velocity, BulletSpeed);
}

ECommandType TankAi::FakeTurn(const ECommandType InCommand)
{
	FakeTurnReturn = InCommand;
	FakeTurnTimer = Settings.GetFakeTurnTime();
	FakeTurnTactic = Tactic;
	Tactic = model::EAiTactic::FakeTurn;
	const bool bFirst{ RollChance(0.5f) };
	if (IsVerticalMove(InCommand))
	{
		return bFirst ? ECommandType::MoveLeft : ECommandType::MoveRight;
	}
	return bFirst ? ECommandType::MoveForward : ECommandType::MoveBack;
}

void TankAi::UpdateFakeTurn(const float InDelta)
{
	if (FakeTurnReturn == ECommandType::Undefined)
	{
		return;
	}
	FakeTurnTimer -= InDelta;
	if (FakeTurnTimer <= 0.0f)
	{
		ForceCommand(FakeTurnReturn);
		FakeTurnReturn = ECommandType::Undefined;
		Tactic = FakeTurnTactic;
	}
}

void TankAi::ForceCommand(const ECommandType InCommand)
{
	PendingCommand = InCommand;
	LastCommand = InCommand;
	PendingTime = Settings.GetMaxTurnWait();
}

void TankAi::React(const float InDelta)
{
	DodgeTimer -= InDelta;
	if (!Owner.IsInWorld())
	{
		return;
	}
	const model::Vec2f Position{ Owner.GetPosition() };
	const bool bDodgeReady{ HasFeature(model::AiFeature::Dodge) && Settings.GetDodgeChance() > 0.0f && DodgeTimer <= 0.0f };
	const Bullet* Threat{ nullptr };
	bool bDodgeRoll{ false };
	if (bDodgeReady)
	{
		const float Radius{ Owner.GetCollisionRect().Size.X * 0.5f + TileSize * 0.25f };
		GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
			{
			if (!Threat && !InBullet.IsDestroying() && InBullet.GetTeam() != Owner.GetTeam() && InBullet.IsInWorld()
				&& model::AiTactics::IsThreat(Position, Radius, InBullet.GetPosition(), InBullet.GetVelocity(), Settings.GetDodgeLookahead()))
			{
				Threat = &InBullet;
			} });
		if (Threat)
		{
			DodgeTimer = Settings.GetDodgeLookahead();
			bDodgeRoll = RollChance(Settings.GetDodgeChance());
		}
	}
	const Vehicle* const Player = AiQueries::FindVisiblePlayer(Owner);
	const bool bSeen{ Player && Player->IsInWorld() };
	const bool bCoverReady{ HasFeature(model::AiFeature::Cover) && DodgeTimer <= 0.0f && bSeen };
	model::UtilityInputs Inputs;
	Inputs.Set("dodge_ready", bDodgeReady ? 1.0f : 0.0f);
	Inputs.Set("threat", Threat ? 1.0f : 0.0f);
	Inputs.Set("dodge_roll", bDodgeRoll ? 1.0f : 0.0f);
	Inputs.Set("cover_ready", bCoverReady ? 1.0f : 0.0f);
	Inputs.Set("reloading", Owner.GetReloadRemaining() > 0.0f ? 1.0f : 0.0f);
	Inputs.Set("exposed", bCoverReady && model::AiTactics::IsExposed(Position, Player->GetPosition(), Settings.GetAimTolerance()) ? 1.0f : 0.0f);

	const std::string Chosen{ ReflexTable.Choose(Inputs) };
	if (Chosen == "dodge" && Threat)
	{
		const model::Vec2f Away{ model::AiTactics::DodgeDirection(Position, Threat->GetPosition(), Threat->GetVelocity()) };
		ForceCommand(AiQueries::MoveAlongMajorAxis(Away));
		Tactic = model::EAiTactic::Dodge;
		FakeTurnReturn = ECommandType::Undefined;
		ThinkTimer = std::max(ThinkTimer, Settings.GetDodgeLookahead());
	}
	else if (Chosen == "cover" && bSeen)
	{
		ForceCommand(AiQueries::MoveAlongMajorAxis(model::AiTactics::SidestepDirection(Position, Player->GetPosition())));
		Tactic = model::EAiTactic::Cover;
		DodgeTimer = Owner.GetReloadRemaining();
		ThinkTimer = std::max(ThinkTimer, DodgeTimer);
	}
}

bool TankAi::IsMovingVertically() const
{
	return std::fabs(Owner.GetDirection().Y) > AxisThreshold;
}

bool TankAi::IsNearCellCenter(const float InDelta) const
{
	const bool bAttached{ Owner.IsInWorld() };
	if (!bAttached || !Owner.HasBounds())
	{
		return true;
	}
	const bool bVertical{ IsMovingVertically() };
	const float Coordinate{ bVertical ? Owner.GetPosition().Y : Owner.GetPosition().X };
	const float Origin{ bVertical ? Owner.GetBounds().GetMinY() : Owner.GetBounds().GetMinX() };
	const float Offset{ std::fmod(Coordinate - Origin, TileSize) - TileSize / 2 };
	return std::fabs(Offset) <= std::max(Settings.GetCellCenterTolerance(), Owner.GetSpeed() * InDelta);
}

void TankAi::ApplyPendingCommand(const float InDelta)
{
	if (PendingCommand == ECommandType::Undefined)
	{
		return;
	}
	PendingTime += InDelta;

	const bool bMovingVertically{ IsMovingVertically() };
	const bool bTurnsAcross{ Owner.IsRunning()
							 && ((IsVerticalMove(PendingCommand) && !bMovingVertically) || (IsHorizontalMove(PendingCommand) && bMovingVertically)) };
	if (bTurnsAcross && !Owner.IsBlocked() && PendingTime < Settings.GetMaxTurnWait() && !IsNearCellCenter(InDelta))
	{
		return;
	}

	Owner.OnCommandReceived(GameCommand(PendingCommand));
	PendingCommand = ECommandType::Undefined;
}

void TankAi::TryToShoot(const float InDelta)
{
	if (!Owner.IsInWorld())
	{
		return;
	}
	const model::Vec2f& Direction{ Owner.GetDirection() };
	const auto IsInLineOfFire = [&](const model::Vec2f& InTarget)
	{
		const model::Vec2f Delta = InTarget - Owner.GetPosition();
		return Delta.Dot(Direction) > 0.0f && std::fabs(Delta.Cross(Direction)) < Settings.GetAimTolerance();
	};
	const auto IsShielded = [&](const float InDistance)
	{
		return AiQueries::IsShieldedAhead(Owner, InDistance);
	};
	const float ClearDistance{ TileSize * Settings.GetClearWayTiles() };
	const bool bWayClear{ !IsShielded(ClearDistance) };
	bool bPlayerAligned{ false };
	bool bPlayerClear{ false };
	bool bBaseAligned{ false };
	bool bBaseClear{ false };
	const Vehicle* const Player = AiQueries::FindVisiblePlayer(Owner);
	if (Player && Player->IsInWorld())
	{
		const model::Vec2f PlayerPoint{ AimPoint(*Player) };
		bPlayerAligned = IsInLineOfFire(PlayerPoint);
		bPlayerClear = bPlayerAligned && !IsShielded((PlayerPoint - Owner.GetPosition()).Length());
	}
	if (HasFeature(model::AiFeature::AttackBase))
	{
		const Wall* const Base = AiQueries::FindBase();
		bBaseAligned = Base && IsInLineOfFire(Base->GetPosition());
		bBaseClear = bBaseAligned && !IsShielded((Base->GetPosition() - Owner.GetPosition()).Length());
	}
	const bool bClearTrigger{ Owner.IsBlocked() || RollChance(Settings.GetClearWayRate() * InDelta) };
	model::UtilityInputs Inputs;
	Inputs.Set("player_aligned", bPlayerAligned ? 1.0f : 0.0f);
	Inputs.Set("player_clear", bPlayerClear ? 1.0f : 0.0f);
	Inputs.Set("base_aligned", bBaseAligned ? 1.0f : 0.0f);
	Inputs.Set("base_clear", bBaseClear ? 1.0f : 0.0f);
	Inputs.Set("random_roll", RollChance(Settings.GetRandomFireRate() * InDelta) ? 1.0f : 0.0f);
	Inputs.Set("way_clear", bWayClear ? 1.0f : 0.0f);
	Inputs.Set("clear_trigger", bClearTrigger ? 1.0f : 0.0f);
	Inputs.Set("ally_clear", HasFeature(model::AiFeature::AvoidFriendlyFire) && AiQueries::IsAllyAhead(Owner, TileSize * 30.0f, Settings.GetAimTolerance()) ? 0.0f : 1.0f);
	Inputs.Set("breakable_ahead", bClearTrigger && AiQueries::FindBreakableAhead(Owner, ClearDistance) ? 1.0f : 0.0f);

	if (FireTable.Choose(Inputs) != "hold_fire")
	{
		Owner.Shoot();
	}
}

} // namespace game
