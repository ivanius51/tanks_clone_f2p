#pragma once

#include "model/combat/AbilityLoadout.h"
#include "model/combat/AmmoStore.h"
#include "model/combat/Concealment.h"
#include "model/combat/DifficultyScales.h"
#include "model/combat/DriverState.h"
#include "model/combat/PhaseTracker.h"
#include "model/combat/RewardData.h"
#include "model/combat/TankArmor.h"
#include "model/combat/WeaponRack.h"
#include "model/component/ComponentSet.h"
#include "model/stats/Buff.h"
#include "model/stats/Stats.h"

namespace game::model
{
/**
 * The components of one tank's rules, composed side by side: each owns its state and the set ticks them and
 * collects their attachments. New components are added as members and registered in the constructor.
 */
class TankComponents
{
public:
	TankComponents();
	TankComponents(const TankComponents&) = delete;
	TankComponents& operator=(const TankComponents&) = delete;

	AmmoStore Ammo;
	Concealment Cover;
	WeaponRack Weapons;
	DifficultyScales Difficulty;
	RewardData Rewards;
	DriverState Driver;
	PhaseTracker Phases;
	StatSet Stats;
	BuffSet Buffs;
	AbilityLoadout Loadout;
	TankArmor Armor;

	void Tick(float InDelta);
	void Describe(AttachmentSet& OutAttachments) const;

private:
	ComponentSet All;
};
} // namespace game::model
