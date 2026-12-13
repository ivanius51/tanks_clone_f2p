#pragma once

#include <algorithm>
#include <cmath>

#include "model/base/MathTypes.h"

namespace game::model
{
/** Tunables of the tank body's motion ("motion" in configs/looks/tank_look.json). Distances are in tiles. */
struct HullMotionSettings
{
	float RecoilTiles{ 0.09f };
	float RecoilReturnSeconds{ 0.09f };
	float LeanTilesPerSpeed{ 0.025f };
	float LeanSeconds{ 0.12f };
	float MaxTiles{ 0.15f };
	/** Faster than this between two frames is a jump (spawn, teleport), not driving. */
	float JumpSpeed{ 20.0f };
};

/**
 * Where the drawn body sits relative to the tank: a shot throws it back against the shot, setting off leaves it behind,
 * braking carries it forward. Offsets are in tiles in screen axes (x right, y up). Cosmetic only.
 */
class HullMotion
{
public:
	explicit HullMotion(const HullMotionSettings& InSettings = HullMotionSettings())
		: Settings(InSettings)
	{
	}

	void Kick(const Vec2f& InShotDirection)
	{
		const float Length{ std::hypot(InShotDirection.X, InShotDirection.Y) };
		if (Length > 0.0f)
		{
			Recoil = InShotDirection * (-Settings.RecoilTiles / Length);
		}
	}

	/** InVelocity is in tiles per second. */
	void Update(const float InDelta, const Vec2f& InVelocity)
	{
		if (InDelta <= 0.0f)
		{
			return;
		}
		if (std::hypot(InVelocity.X, InVelocity.Y) > Settings.JumpSpeed)
		{
			return;
		}
		const float Follow{ 1.0f - std::exp(-InDelta / Settings.LeanSeconds) };
		Carried = Carried + (InVelocity - Carried) * Follow;
		Lean = (Carried - InVelocity) * Settings.LeanTilesPerSpeed;
		Recoil = Recoil * std::exp(-InDelta / Settings.RecoilReturnSeconds);
	}

	Vec2f GetOffset() const
	{
		const Vec2f Offset{ Recoil + Lean };
		const float Length{ std::hypot(Offset.X, Offset.Y) };
		return Length > Settings.MaxTiles ? Offset * (Settings.MaxTiles / Length) : Offset;
	}

private:
	HullMotionSettings Settings;
	Vec2f Recoil{ 0.0f, 0.0f };
	Vec2f Lean{ 0.0f, 0.0f };
	Vec2f Carried{ 0.0f, 0.0f };
};
} // namespace game::model
