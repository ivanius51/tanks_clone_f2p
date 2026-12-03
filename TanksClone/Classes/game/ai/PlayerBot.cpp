#include "game/ai/PlayerBot.h"

#include <cmath>

#include "game/ai/AiQueries.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/objects/Vehicle.h"

namespace game
{

namespace
{
	Vehicle* FindDrivablePlayer()
	{
		Vehicle* Player = AiQueries::FindPlayer();
		return Player && Player->GetVisual() ? Player : nullptr;
	}

	model::Vec2f AxisTowards(const model::Vec2f& InDelta, const bool bInVertical)
	{
		return bInVertical ? model::Vec2f(0.0f, InDelta.Y > 0.0f ? 1.0f : -1.0f) : model::Vec2f(InDelta.X > 0.0f ? 1.0f : -1.0f, 0.0f);
	}
}

PlayerBot::PlayerBot()
	: Settings(AiSettingsLoader::LoadPlayerBot())
{
}

void PlayerBot::Update(const float InDelta)
{
	Vehicle* Player = FindDrivablePlayer();
	if (!Player)
	{
		return;
	}

	ChooseWeapon(*Player);

	BlockedTimer = Player->IsBlocked() ? BlockedTimer + InDelta : 0.0f;
	ThinkTimer -= InDelta;
	if (ThinkTimer <= 0.0f || BlockedTimer > Settings.GetStuckTime())
	{
		Think();
		ThinkTimer = Settings.GetThinkInterval();
		BlockedTimer = 0.0f;
	}

	// Something in the way (usually a brick wall): shoot it.
	if (Player->IsBlocked())
	{
		Player->Shoot();
	}

	ShootWhenLinedUp(*Player);
}

void PlayerBot::ShootWhenLinedUp(Vehicle& InPlayer)
{
	const Vehicle* Enemy = AiQueries::FindNearestEnemy(InPlayer.GetPosition());
	if (!Enemy)
	{
		return;
	}
	const auto Delta = Enemy->GetPosition() - InPlayer.GetPosition();
	const auto& Direction = InPlayer.GetDirection();
	if (Delta.Dot(Direction) > 0.0f && std::fabs(Delta.Cross(Direction)) < Settings.GetAimTolerance())
	{
		InPlayer.Shoot();
	}
	if (Delta.Length() < Settings.GetAbilityRange())
	{
		InPlayer.UseSecondaryAbility();
	}
}

void PlayerBot::ChooseWeapon(Vehicle& InPlayer)
{
	const bool bUsesAmmo = InPlayer.GetActiveWeapon().bUsesAmmo;
	const bool bOutOfShells = bUsesAmmo && !InPlayer.CanFireActiveWeapon();
	const bool bShellsBack = !bUsesAmmo && InPlayer.GetAmmo() > 0;
	if (bOutOfShells || bShellsBack)
	{
		InPlayer.SwitchWeapon();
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
	Vehicle* Player = FindDrivablePlayer();
	if (!Player)
	{
		return;
	}

	const Vehicle* Enemy = AiQueries::FindNearestEnemy(Player->GetPosition());
	const ECommandType Move = Enemy
								  ? ChooseMoveTowards(*Player, Enemy->GetPosition() - Player->GetPosition())
								  : ChooseMoveWithoutEnemies(*Player);
	GiveMove(*Player, Move);
}

ECommandType PlayerBot::ChooseMoveWithoutEnemies(const Vehicle& InPlayer) const
{
	// Back off towards the home row, so the bot never sits on a spawn point (an occupied spawn point sends nobody).
	const bool bAtHome = !InPlayer.HasBounds() || InPlayer.GetPosition().Y < InPlayer.GetBounds().GetMinY() + Settings.GetHomeHeight();
	return bAtHome || InPlayer.IsBlocked() ? ECommandType::Stop : ECommandType::MoveBack;
}

ECommandType PlayerBot::ChooseMoveTowards(const Vehicle& InPlayer, const model::Vec2f& InDelta) const
{
	if (InPlayer.IsBlocked())
	{
		return AiQueries::RandomMove();
	}

	const float AimTolerance = Settings.GetAimTolerance();
	const bool bLinedUpVertically = std::fabs(InDelta.X) < AimTolerance;
	const bool bLinedUpHorizontally = std::fabs(InDelta.Y) < AimTolerance;
	if (!bLinedUpVertically && !bLinedUpHorizontally)
	{
		return AiQueries::MoveAlongMinorAxis(InDelta);
	}

	const model::Vec2f Wanted = AxisTowards(InDelta, bLinedUpVertically);
	const bool bFacesEnemy = InPlayer.GetDirection().Dot(Wanted) > Settings.GetFacingAlignment();
	if (bFacesEnemy && InDelta.Length() < Settings.GetHoldDistance())
	{
		return ECommandType::Stop;
	}
	return bLinedUpVertically
			   ? (InDelta.Y > 0.0f ? ECommandType::MoveForward : ECommandType::MoveBack)
			   : (InDelta.X > 0.0f ? ECommandType::MoveRight : ECommandType::MoveLeft);
}

void PlayerBot::GiveMove(Vehicle& InPlayer, const ECommandType InMove)
{
	LastMove = InMove;
	InPlayer.OnCommandReceived(GameCommand(InMove));
}

} // namespace game
