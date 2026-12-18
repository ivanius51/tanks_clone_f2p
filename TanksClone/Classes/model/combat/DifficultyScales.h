#pragma once

#include "model/component/Component.h"
#include "model/progression/DifficultyBook.h"

namespace game::model
{
/**
 * What the chosen difficulty mode does to one tank: damage, reload, shell speed and ability cool-down scales, plus the
 * friendly-fire and shell-clash switches. Plain data, set once when the mode is applied.
 */
class DifficultyScales final : public IComponent
{
public:
	/** Takes the tank scales from a mode; reload, shell speed and cool-down never drop below 0.05. */
	void Apply(const DifficultyDef& InMode);

	/** A tank's maximum health after the mode's scale. */
	int ScaleHealth(int InMaxHealth) const;
	/** A shot's damage after the scale; never below 1. */
	int ScaleDamage(int InBaseDamage) const;

	float GetReloadScale() const { return ReloadScale; }
	float GetBulletSpeedScale() const { return BulletSpeedScale; }
	float GetCooldownScale() const { return CooldownScale; }

	void SetFriendlyFire(const bool bInEnabled) { bFriendlyFire = bInEnabled; }
	bool IsFriendlyFire() const { return bFriendlyFire; }
	float GetFriendlyFireShare() const { return FriendlyFireShare; }
	void SetBulletClash(const bool bInEnabled) { bBulletClash = bInEnabled; }
	bool HasBulletClash() const { return bBulletClash; }

private:
	float HealthScale{ 1.0f };
	float DamageScale{ 1.0f };
	float ReloadScale{ 1.0f };
	float BulletSpeedScale{ 1.0f };
	float CooldownScale{ 1.0f };
	bool bFriendlyFire{ false };
	float FriendlyFireShare{ 1.0f };
	bool bBulletClash{ false };
};
} // namespace game::model
