#pragma once

#include <algorithm>
#include <cmath>

#include "model/base/MathTypes.h"

namespace game::model
{
/** Tunables of the camera shake ("shake" in configs/looks/tank_look.json). */
struct ScreenShakeSettings
{
	float MaxPixels{ 6.0f };
	float FadeSeconds{ 0.45f };
	float Frequency{ 24.0f };
};

/**
 * Camera shake from a "trauma" level in [0, 1] that fades over time; the offset grows with its square, so small hits stay
 * subtle. The wobble is a fixed wave, not random numbers: it never disturbs the game's random sequence.
 */
class ScreenShake
{
public:
	explicit ScreenShake(const ScreenShakeSettings& InSettings = ScreenShakeSettings())
		: Settings(InSettings)
	{
	}

	void Add(const float InStrength) { Trauma = std::clamp(Trauma + InStrength, 0.0f, 1.0f); }

	void Update(const float InDelta)
	{
		Time += InDelta;
		Trauma = std::max(0.0f, Trauma - InDelta / Settings.FadeSeconds);
	}

	float GetTrauma() const { return Trauma; }

	Vec2f GetOffset() const
	{
		const float Reach{ Settings.MaxPixels * Trauma * Trauma };
		const float Phase{ Time * Settings.Frequency * 6.2831853f };
		return Vec2f(std::sin(Phase) * Reach, std::sin(Phase * 1.31f + 1.7f) * Reach);
	}

private:
	ScreenShakeSettings Settings;
	float Trauma{ 0.0f };
	float Time{ 0.0f };
};
} // namespace game::model
