#include "model/physics/CornerSlide.h"

#include <algorithm>
#include <cmath>
#include "model/base/MathTypes.h"

namespace game::model::collision
{
bool FindCornerSlide(const Vec2f& InPosition, const Vec2f& InDirection, const float InStep, const float InAssist, const float InProbeStep,
	const TFunctionRef<bool(const Vec2f&)> InCanMoveTo, Vec2f& OutPosition)
{
	if (InAssist <= 0.0f || InProbeStep <= 0.0f)
	{
		return false;
	}
	const Vec2f Side(std::fabs(InDirection.Y), std::fabs(InDirection.X));
	for (float Shift = InProbeStep; Shift <= InAssist; Shift += InProbeStep)
	{
		for (const float Sign : { 1.0f, -1.0f })
		{
			const Vec2f Shifted{ InPosition + Side * (Sign * Shift) };
			if (!InCanMoveTo(Shifted) || !InCanMoveTo(Shifted + InDirection * InStep))
			{
				continue;
			}
			const Vec2f Slide{ InPosition + Side * (Sign * std::min(Shift, InStep)) };
			if (!InCanMoveTo(Slide))
			{
				return false;
			}
			OutPosition = Slide;
			return true;
		}
	}
	return false;
}
} // namespace game::model::collision
