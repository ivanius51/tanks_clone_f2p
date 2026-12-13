#include "model/render/ViewCamera.h"

#include <algorithm>
#include <cmath>

namespace game::model
{
namespace
{
	constexpr float DegreesToRadians{ 3.14159265358979f / 180.0f };
}

ViewCamera::ViewCamera(const float InPitchDeg)
{
	SetPitchDeg(InPitchDeg);
}

void ViewCamera::SetPitchDeg(const float InPitchDeg)
{
	PitchDeg = std::clamp(InPitchDeg, MinPitchDeg, MaxPitchDeg);
}

float ViewCamera::GetSquash() const
{
	return std::sin(PitchDeg * DegreesToRadians);
}

float ViewCamera::GetSideHeight(const float InHeight) const
{
	return InHeight * std::cos(PitchDeg * DegreesToRadians);
}

float ViewCamera::GetLift(const float InHeight) const
{
	return GetSideHeight(InHeight);
}

Vec2f ViewCamera::ProjectGround(const Vec2f& InGroundOffset) const
{
	return { InGroundOffset.X, InGroundOffset.Y * GetSquash() };
}
} // namespace game::model
