#include "model/combat/HitResolver.h"

#include <algorithm>
#include <cmath>

namespace game::model
{

ArmorOutcome ResolveArmor(const int InDamage, const int InArmor, const bool bInInvulnerable)
{
	ArmorOutcome Outcome;
	if (InDamage <= 0)
	{
		return Outcome;
	}
	Outcome.bInvulnerable = bInInvulnerable;
	Outcome.bArmorAbsorbed = bInInvulnerable || (InArmor > 0 && InDamage <= InArmor);
	Outcome.Damage = bInInvulnerable ? 0 : std::max(1, InDamage - InArmor);
	return Outcome;
}

TankHitOutcome ResolveTankHit(const TankHitInput& InHit)
{
	TankHitOutcome Outcome;
	Outcome.Side = ShotSideClassifier::Classify(InHit.Facing, InHit.ShotDirection);
	if (Outcome.Side == ShotSide::Front && InHit.bFrontalShield && InHit.Damage > 0)
	{
		Outcome.bBlockedByShield = true;
		return Outcome;
	}
	const float Scale{ Outcome.Side == ShotSide::Back ? InHit.RearDamageScale : 1.0f };
	Outcome.ScaledDamage = static_cast<int>(std::round(InHit.Damage * Scale));
	Outcome.Armor = ResolveArmor(Outcome.ScaledDamage, InHit.Armor, InHit.bInvulnerable);
	return Outcome;
}

bool SideHitTracker::Add(const int InHealthLost, const int InMaxHealth, const float InStopShare)
{
	Lost += std::max(0, InHealthLost);
	if (InMaxHealth <= 0 || Lost <= InStopShare * InMaxHealth)
	{
		return false;
	}
	Lost = 0;
	return true;
}

} // namespace game::model
