#include "model/combat/TankArmor.h"

namespace game::model
{

void TankArmor::Configure(const bool bInFrontalShield, const float InRearDamageScale)
{
	bFrontalShield = bInFrontalShield;
	RearDamageScale = InRearDamageScale;
}

TankHitInput TankArmor::MakeHit(const Vec2f& InFacing, const Vec2f& InShotDirection, const int InDamage, const int InArmor, const bool bInInvulnerable) const
{
	TankHitInput Hit;
	Hit.Facing = InFacing;
	Hit.ShotDirection = InShotDirection;
	Hit.Damage = InDamage;
	Hit.bFrontalShield = bFrontalShield;
	Hit.RearDamageScale = RearDamageScale;
	Hit.Armor = InArmor;
	Hit.bInvulnerable = bInInvulnerable;
	return Hit;
}

} // namespace game::model
