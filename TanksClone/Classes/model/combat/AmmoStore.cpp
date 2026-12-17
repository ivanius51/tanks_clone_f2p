#include "model/combat/AmmoStore.h"

#include <algorithm>

namespace game::model
{

void AmmoStore::Add(const int InAmount, const int InMax)
{
	if (!bUnlimited)
	{
		Count = std::min(InMax, Count + InAmount);
	}
}

void AmmoStore::Set(const int InAmount, const int InMax)
{
	if (!bUnlimited)
	{
		Count = std::max(0, std::min(InMax, InAmount));
	}
}

void AmmoStore::Clamp(const int InMax)
{
	if (!bUnlimited)
	{
		Count = std::min(Count, InMax);
	}
}

void AmmoStore::Fill(const int InMax)
{
	Count = bUnlimited ? 0 : InMax;
}

void AmmoStore::Spend(const bool bInUsesAmmo)
{
	if (bInUsesAmmo && !bUnlimited)
	{
		--Count;
	}
}

bool AmmoStore::CanFire(const bool bInUsesAmmo) const
{
	return !bInUsesAmmo || bUnlimited || Count > 0;
}

} // namespace game::model
