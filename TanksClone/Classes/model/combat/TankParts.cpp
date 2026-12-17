#include "model/combat/TankParts.h"

namespace game::model
{

TankParts::TankParts()
{
	All.PushBack(&Ammo);
	All.PushBack(&Cover);
	All.PushBack(&Weapons);
}

void TankParts::Tick(const float InDelta)
{
	for (ITankPart* const Part : All)
	{
		Part->Tick(InDelta);
	}
}

void TankParts::Describe(AttachmentSet& OutAttachments) const
{
	for (const ITankPart* const Part : All)
	{
		Part->Describe(OutAttachments);
	}
}

} // namespace game::model
