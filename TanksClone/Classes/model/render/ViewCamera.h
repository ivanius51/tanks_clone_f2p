#pragma once

#include "model/base/MathTypes.h"

namespace game::model
{
/**
 * The fake 3D camera: one pitch angle above the ground (90 = straight down). Everything tall is drawn from it:
 * the ground squash, the visible side of a wall or a hull, and the screen lift of a raised part such as a turret.
 * Heights and offsets are in tiles.
 */
class ViewCamera
{
public:
	ViewCamera() = default;
	explicit ViewCamera(float InPitchDeg);

	float GetPitchDeg() const { return PitchDeg; }
	void SetPitchDeg(float InPitchDeg);

	float GetSquash() const;
	float GetSideHeight(float InHeight) const;
	float GetLift(float InHeight) const;
	Vec2f ProjectGround(const Vec2f& InGroundOffset) const;

	static constexpr float MinPitchDeg = 30.0f;
	static constexpr float MaxPitchDeg = 90.0f;

private:
	float PitchDeg{ 51.26f };
};
} // namespace game::model
