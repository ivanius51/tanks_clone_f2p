#include "model/render/ShadowShape.h"

#include <algorithm>
#include <cmath>

namespace game::model
{
ShadowShape ShadowShape::Compute(const Vec2f& InFall, const Vec2f& InSize)
{
	ShadowShape Result;
	const float Reach{ std::sqrt(InFall.X * InFall.X + InFall.Y * InFall.Y) };
	if (Reach < 0.0001f)
	{
		return Result;
	}
	Result.Axis = Vec2f(InFall.X / Reach, InFall.Y / Reach);
	// The silhouette's width as seen along the axis: the stretch adds the reach to it.
	const float Extent{ std::max(std::fabs(Result.Axis.X) * InSize.X + std::fabs(Result.Axis.Y) * InSize.Y, 1.0f) };
	Result.Stretch = 1.0f + Reach / Extent;
	Result.Offset = Vec2f(InFall.X * 0.5f, InFall.Y * 0.5f);
	return Result;
}
} // namespace game::model
