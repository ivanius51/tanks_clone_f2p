#include "model/combat/TankComponents.h"

namespace game::model
{

TankComponents::TankComponents()
{
	All.Register(&Ammo);
	All.Register(&Cover);
	All.Register(&Weapons);
	All.Register(&Difficulty);
	All.Register(&Rewards);
	All.Register(&Driver);
	All.Register(&Phases);
	All.Register(&Stats);
	All.Register(&Buffs);
	All.Register(&Loadout);
	All.Register(&Armor);
}

void TankComponents::Tick(const float InDelta)
{
	All.Tick(InDelta);
}

void TankComponents::Describe(AttachmentSet& OutAttachments) const
{
	All.Describe(OutAttachments);
}

} // namespace game::model
