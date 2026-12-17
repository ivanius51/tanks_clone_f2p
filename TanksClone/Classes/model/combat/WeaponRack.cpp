#include "model/combat/WeaponRack.h"

#include <algorithm>

namespace game::model
{

void WeaponRack::Clear()
{
	Slots.Clear();
	Active = 0;
	BurstLeft = 0;
}

void WeaponRack::Add(const WeaponTiming& InTiming)
{
	Slot Added;
	Added.Timing = InTiming;
	Slots.PushBack(Added);
}

bool WeaponRack::Select(const std::size_t InIndex)
{
	if (InIndex >= Slots.Size())
	{
		return false;
	}
	Active = InIndex;
	return true;
}

bool WeaponRack::SelectNext()
{
	return Slots.Size() > 1 && Select((Active + 1) % Slots.Size());
}

float WeaponRack::GetReloadRemaining() const
{
	return Slots.IsEmpty() ? 0.0f : Slots[Active].Reload;
}

void WeaponRack::OnFired(const float InReloadTime)
{
	Slot& Gun{ Slots[Active] };
	BurstLeft = std::max(0, Gun.Timing.BurstCount - 1);
	BurstTimer = Gun.Timing.BurstInterval;
	BurstGun = Active;
	Gun.Reload = InReloadTime;
	Gun.SinceShot = 0.0f;
	if (Gun.Timing.HeatShots > 0 && ++Gun.Heat >= static_cast<float>(Gun.Timing.HeatShots))
	{
		Gun.Heat = 0.0f;
		Gun.Reload = std::max(Gun.Reload, Gun.Timing.CoolTime);
	}
}

void WeaponRack::Tick(const float InDelta)
{
	for (Slot& Gun : Slots)
	{
		Gun.SinceShot += InDelta;
		if (Gun.Timing.HeatShots > 0 && Gun.SinceShot > Gun.Timing.CoolDelay)
		{
			Gun.Heat = std::max(0.0f, Gun.Heat - InDelta * Gun.Timing.HeatShots / std::max(Gun.Timing.CoolTime, 0.01f));
		}
	}
	for (Slot& Gun : Slots)
	{
		Gun.Reload = std::max(0.0f, Gun.Reload - InDelta);
	}
}

bool WeaponRack::IsBurstDue(const float InDelta, const bool bInTurning, const bool bInCanShoot)
{
	if (BurstLeft <= 0)
	{
		return false;
	}
	BurstTimer -= InDelta;
	if (BurstTimer > 0.0f || bInTurning)
	{
		return false;
	}
	if (BurstGun != Active || !bInCanShoot)
	{
		BurstLeft = 0;
		return false;
	}
	return true;
}

void WeaponRack::BurstFired()
{
	--BurstLeft;
	BurstTimer = Slots[BurstGun].Timing.BurstInterval;
}

bool WeaponRack::TakeQueuedShot()
{
	const bool bWas{ bShotQueued };
	bShotQueued = false;
	return bWas;
}

} // namespace game::model
