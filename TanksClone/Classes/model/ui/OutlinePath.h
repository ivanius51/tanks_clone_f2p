#pragma once

#include "model/base/MathTypes.h"
#include "templates/TContainers.h"

namespace game::model
{
/**
 * The outline of a rounded rectangle centred on the origin (Y up), as points of a line that starts at the top centre and
 * runs clockwise for InFraction of the whole way round. Empty for nothing to draw.
 */
TArray<Vec2f> RoundedOutline(const Vec2f& InHalf, float InRadius, float InFraction);
} // namespace game::model
