#pragma once

#include <algorithm>
#include <cstdint>

namespace game::model
{
/**
 * Turns uneven frame times into equal simulation steps. A frame that took too long is not caught up beyond
 * MaxSteps: the game slows down instead of spending ever longer on each frame.
 */
class FixedStep
{
public:
	static constexpr float DefaultSeconds = 1.0f / 60.0f;
	static constexpr int DefaultMaxSteps = 5;

	explicit FixedStep(const float InSeconds = DefaultSeconds, const int InMaxSteps = DefaultMaxSteps)
		: Seconds(InSeconds)
		, MaxSteps(InMaxSteps)
	{
	}

	/** How many steps to run for this frame. */
	int Advance(const float InDelta)
	{
		Pending += std::max(0.0f, InDelta);
		int Steps = 0;
		// A frame a hair shorter than a step (vsync jitter) still runs it.
		while (Pending >= Seconds * (1.0f - Slack) && Steps < MaxSteps)
		{
			Pending -= Seconds;
			++Steps;
		}
		if (Steps == MaxSteps)
		{
			Pending = std::min(Pending, Seconds);
		}
		return Steps;
	}

	void Reset() { Pending = 0.0f; }
	float GetSeconds() const { return Seconds; }

private:
	static constexpr float Slack = 0.001f;

	float Seconds;
	int MaxSteps;
	float Pending = 0.0f;
};
} // namespace game::model
