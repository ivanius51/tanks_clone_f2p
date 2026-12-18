#pragma once

#include "model/base/MathTypes.h"
#include "model/combat/ShotSide.h"

namespace game::model
{
/** What a vehicle takes from one damage: armor and invulnerability, with no direction (a blast, a script). */
struct ArmorOutcome
{
	/** Health to take off; 0 when invulnerable or when there was nothing to take. */
	int Damage{ 0 };
	bool bInvulnerable{ false };
	/** The hit is blocked or armor cut it down to the minimum of 1: the armor sound plays instead of the hit sound. */
	bool bArmorAbsorbed{ false };
};

/** A shell hitting a vehicle: which way it faces, where the shot came from, and what protects it. */
struct TankHitInput
{
	Vec2f Facing;
	Vec2f ShotDirection;
	int Damage{ 0 };
	bool bFrontalShield{ false };
	float RearDamageScale{ 1.0f };
	int Armor{ 0 };
	bool bInvulnerable{ false };
};

/** What a shell did to a vehicle: the side it struck, whether the shield stopped it, and the damage that remains. */
struct TankHitOutcome
{
	ShotSide Side{ ShotSide::Side };
	/** The frontal shield stopped the shot before any damage: no hit is counted. */
	bool bBlockedByShield{ false };
	/** Damage after the rear scale, before armor. */
	int ScaledDamage{ 0 };
	ArmorOutcome Armor;
};

/** Armor takes its value off a hit but never below 1; an invulnerable vehicle takes nothing. */
ArmorOutcome ResolveArmor(int InDamage, int InArmor, bool bInInvulnerable);

/** A shell against a vehicle: side from the facing, shield on the front, rear scale on the back, then armor. */
TankHitOutcome ResolveTankHit(const TankHitInput& InHit);

/**
 * The health of the wreck a destroyed tank leaves: the full wreck health less the share the last hit overshot
 * (overkill over InOverkillShare of the tank's maximum health), never below 1.
 */
int ResolveWreckHealth(int InFullHealth, int InOverkill, int InMaxHealth, float InOverkillShare);

/** Counts health lost to side hits; once it passes a share of the maximum, the vehicle stops. */
class SideHitTracker
{
public:
	/** Adds the loss; true (and the count restarts) when the total now passes InStopShare of InMaxHealth. */
	bool Add(int InHealthLost, int InMaxHealth, float InStopShare);
	int GetLost() const { return Lost; }

private:
	int Lost{ 0 };
};
} // namespace game::model
