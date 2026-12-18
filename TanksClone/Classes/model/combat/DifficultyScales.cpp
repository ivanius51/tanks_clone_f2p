#include "model/combat/DifficultyScales.h"

#include <algorithm>
#include <cmath>

namespace game::model
{

void DifficultyScales::Apply(const DifficultyDef& InMode)
{
	DamageScale = std::max(0.0f, InMode.EnemyDamage);
	ReloadScale = std::max(0.05f, InMode.ReloadTime);
	BulletSpeedScale = std::max(0.05f, InMode.BulletSpeed);
	CooldownScale = std::max(0.05f, InMode.AbilityCooldown);
	bFriendlyFire = InMode.bFriendlyFire;
	FriendlyFireShare = InMode.FriendlyFireShare;
	bBulletClash = InMode.bBulletClash;
}

int DifficultyScales::ScaleDamage(const int InBaseDamage) const
{
	return std::max(1, static_cast<int>(std::lround(InBaseDamage * DamageScale)));
}

} // namespace game::model
