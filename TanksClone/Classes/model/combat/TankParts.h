#pragma once

#include "model/combat/AmmoStore.h"
#include "model/combat/Concealment.h"
#include "model/combat/TankPart.h"
#include "model/combat/WeaponRack.h"
#include "templates/TContainers.h"

namespace game::model
{
/**
 * The parts of one tank's rules, composed side by side: each owns its state and the container ticks them and
 * collects their attachments. New parts are added as members and registered in the constructor.
 */
class TankParts
{
public:
	TankParts();
	TankParts(const TankParts&) = delete;
	TankParts& operator=(const TankParts&) = delete;

	AmmoStore Ammo;
	Concealment Cover;
	WeaponRack Weapons;

	void Tick(float InDelta);
	void Describe(AttachmentSet& OutAttachments) const;

private:
	TArray<ITankPart*> All;
};
} // namespace game::model
