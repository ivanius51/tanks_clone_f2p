#pragma once

#include "model/combat/HitResolver.h"
#include "model/component/Component.h"

namespace game::model
{
/**
 * What protects one tank against shells besides the armor stat: a frontal shield, the damage scale of rear hits, and
 * the running count of health lost to side hits. It builds the input for the hit decider and keeps the side loss.
 */
class TankArmor final : public IComponent
{
public:
	/** Sets the protection from the tank's definition; the side loss already counted stays. */
	void Configure(bool bInFrontalShield, float InRearDamageScale);

	bool HasFrontalShield() const { return bFrontalShield; }
	float GetRearDamageScale() const { return RearDamageScale; }

	/** The decider input for a shell that arrives along InShotDirection at a tank facing InFacing. */
	TankHitInput MakeHit(const Vec2f& InFacing, const Vec2f& InShotDirection, int InDamage, int InArmor, bool bInInvulnerable) const;

	/** Adds health lost to a side hit; true when the total now passes the stop share of the maximum (and restarts). */
	bool AddSideLoss(int InHealthLost, int InMaxHealth, float InStopShare) { return SideLoss.Add(InHealthLost, InMaxHealth, InStopShare); }
	int GetSideLoss() const { return SideLoss.GetLost(); }

private:
	bool bFrontalShield{ false };
	float RearDamageScale{ 1.0f };
	SideHitTracker SideLoss;
};
} // namespace game::model
