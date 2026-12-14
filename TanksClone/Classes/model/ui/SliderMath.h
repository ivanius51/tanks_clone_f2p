#pragma once

namespace game::model
{
/**
 * The value a slider shows at InFraction (0..1) of its track: steps of InStep counted from InMin, kept inside the range.
 * A step of 0 moves freely.
 */
float SliderValueAt(float InFraction, float InMin, float InMax, float InStep);
} // namespace game::model
