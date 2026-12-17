#include "model/combat/Concealment.h"

#include <algorithm>

namespace game::model
{

void Concealment::SetGround(const float InSightTiles, const float InOpacity, const float InRevealTime)
{
	SightTiles = InSightTiles;
	Opacity = InOpacity;
	RevealTime = InRevealTime;
}

void Concealment::Tick(const float InDelta)
{
	RevealTimer = std::max(0.0f, RevealTimer - InDelta);
}

void Concealment::Describe(AttachmentSet& OutAttachments) const
{
	OutAttachments.Add({ "cloak", "cloak", "center", "", "", IsConcealed() });
}

bool Concealment::ConsumeChange()
{
	const bool bConcealed{ IsConcealed() };
	if (bConcealed == bShown)
	{
		return false;
	}
	bShown = bConcealed;
	return true;
}

} // namespace game::model
