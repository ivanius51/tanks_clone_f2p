#include "model/combat/PickupLifetime.h"

#include <algorithm>
#include <cmath>

namespace game::model
{

void PickupLifetime::Configure(const float InLifetime, const float InBlinkTime, const float InBlinkPeriod)
{
	Lifetime = InLifetime;
	BlinkTime = InBlinkTime;
	BlinkPeriod = std::max(0.01f, InBlinkPeriod);
}

bool PickupLifetime::Tick(const float InDelta)
{
	if (Lifetime <= 0.0f)
	{
		return true;
	}
	Age += InDelta;
	return Age < Lifetime;
}

bool PickupLifetime::IsVisible() const
{
	if (Lifetime <= 0.0f || Lifetime - Age >= BlinkTime)
	{
		return true;
	}
	return std::fmod(Age, BlinkPeriod * 2) < BlinkPeriod;
}

float PickupLifetime::GetSecondsLeft() const
{
	return Lifetime > 0.0f ? Lifetime - Age : NeverVanishes;
}

} // namespace game::model
