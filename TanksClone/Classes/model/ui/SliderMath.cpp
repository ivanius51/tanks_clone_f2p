#include "model/ui/SliderMath.h"

#include <algorithm>
#include <cmath>

namespace game::model
{

float SliderValueAt(const float InFraction, const float InMin, const float InMax, const float InStep)
{
	const float Span{ InMax - InMin };
	if (Span <= 0.0f)
	{
		return InMin;
	}
	const float Offset{ std::clamp(InFraction, 0.0f, 1.0f) * Span };
	if (InStep <= 0.0f)
	{
		return InMin + Offset;
	}
	return std::min(InMin + std::round(Offset / InStep) * InStep, InMax);
}

} // namespace game::model
