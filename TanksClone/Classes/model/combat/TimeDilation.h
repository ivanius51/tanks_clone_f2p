#pragma once

#include <algorithm>

namespace game::model
{
/** Tunables of slow motion ("slow_motion" in configs/resources.json). */
struct TimeDilationSettings
{
	float WorldScale = 0.35f;
	float DrainSeconds = 4.0f;
	float RechargeSeconds = 12.0f;
	float MinToStart = 0.25f;
};

/** Slow motion: while on, the world runs at WorldScale and the player at full speed, until the charge runs out. */
class TimeDilation
{
public:
	explicit TimeDilation(const TimeDilationSettings& InSettings = TimeDilationSettings())
		: Settings(InSettings)
	{
	}

	/** False when there is not enough charge to start. */
	bool Toggle()
	{
		if (!bActive && Charge < Settings.MinToStart)
		{
			return false;
		}
		bActive = !bActive;
		return true;
	}

	/** InDelta is the player's time. */
	void Update(const float InDelta)
	{
		Charge = std::clamp(Charge + (bActive ? -InDelta / Settings.DrainSeconds : InDelta / Settings.RechargeSeconds), 0.0f, 1.0f);
		bActive = bActive && Charge > 0.0f;
	}

	bool IsActive() const { return bActive; }
	float GetCharge() const { return Charge; }
	float GetWorldScale() const { return bActive ? Settings.WorldScale : 1.0f; }

private:
	TimeDilationSettings Settings;
	float Charge = 1.0f;
	bool bActive = false;
};
} // namespace game::model
