#pragma once

#include <cstdint>

#include "templates/TContainers.h"

namespace game::model
{
/**
 * A coarse map of soft light and dark drifts over the ground (value noise, two scales), one RGBA pixel per sample, rows from the top.
 * 128 is neutral; drawn multiplied over the floor it breaks the repetition of the ground tiles when seen from far away.
 */
class DecorMood
{
public:
	/** `InAmount` is the strongest lightening or darkening, 0..1; `InScaleSamples` the size of the biggest drift in samples. */
	static TArray<std::uint8_t> Generate(int InWidth, int InHeight, unsigned InSeed, float InAmount, float InScaleSamples, const std::uint8_t* InTint);
};
} // namespace game::model
