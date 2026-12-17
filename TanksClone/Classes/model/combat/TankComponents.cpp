#include "model/combat/TankComponents.h"

namespace game::model
{

TankComponents::TankComponents()
{
	All.Register(&Ammo);
	All.Register(&Cover);
	All.Register(&Weapons);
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
