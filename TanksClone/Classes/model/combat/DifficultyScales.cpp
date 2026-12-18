#include "model/combat/DifficultyScales.h"

#include <algorithm>
#include <cmath>

namespace game::model
{

void DifficultyScales::Apply(const DifficultyDef& InMode)
{
	HealthScale = InMode.EnemyHealth;
	DamageScale = std::max(0.0f, InMode.EnemyDamage);
	ReloadScale = std::max(0.05f, InMode.ReloadTime);
	BulletSpeedScale = std::max(0.05f, InMode.BulletSpeed);
	CooldownScale = std::max(0.05f, InMode.AbilityCooldown);
	bFriendlyFire = InMode.bFriendlyFire;
	FriendlyFireShare = InMode.FriendlyFireShare;
	bBulletClash = InMode.bBulletClash;
}

int DifficultyScales::ScaleHealth(const int InMaxHealth) const
{
	return static_cast<int>(std::lround(InMaxHealth * HealthScale));
}

int DifficultyScales::ScaleDamage(const int InBaseDamage) const
{
	return std::max(1, static_cast<int>(std::lround(InBaseDamage * DamageScale)));
}

} // namespace game::model
