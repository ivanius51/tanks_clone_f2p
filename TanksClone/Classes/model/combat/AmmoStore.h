#pragma once

#include "model/component/Component.h"

namespace game::model
{
/** The shells a tank carries. The maximum comes from the tank's stats, so the caller passes it in. */
class AmmoStore final : public IComponent
{
public:
	void SetUnlimited(const bool bInUnlimited) { bUnlimited = bInUnlimited; }
	bool IsUnlimited() const { return bUnlimited; }
	int GetCount() const { return Count; }

	/** Adds shells up to the maximum; an unlimited store ignores it. */
	void Add(int InAmount, int InMax);
	void Set(int InAmount, int InMax);
	/** A lower maximum cuts the stock down to it. */
	void Clamp(int InMax);
	void Fill(int InMax);
	/** Takes one shell for a shot that uses ammo. */
	void Spend(bool bInUsesAmmo);
	bool CanFire(bool bInUsesAmmo) const;

private:
	int Count{ 0 };
	bool bUnlimited{ false };
};
} // namespace game::model
