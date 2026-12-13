#pragma once

#include "templates/TFunctionRef.h"

namespace game::model
{
struct Vec2f;
}

namespace game::model::collision
{
/**
 * The rule for a body that drives into a corner: the nearest shift sideways (probed in steps up to InAssist, one side then the
 * other) after which the way ahead is free. OutPosition is where the body goes this step: it moves the shift or the step, whichever is smaller,
 * so it glides along the edge and does not jump. False when no shift frees the way.
 * InCanMoveTo answers whether the body fits at a position; InDirection is a unit vector along an axis.
 */
bool FindCornerSlide(const Vec2f& InPosition, const Vec2f& InDirection, float InStep, float InAssist, float InProbeStep,
	TFunctionRef<bool(const Vec2f&)> InCanMoveTo, Vec2f& OutPosition);
} // namespace game::model::collision
