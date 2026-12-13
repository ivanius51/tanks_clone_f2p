#pragma once

#include <algorithm>

#include "model/base/MathTypes.h"
#include "templates/TContainers.h"

namespace game::model
{
struct GhostSample
{
	float Time{ 0.0f };
	Vec2f Position{ 0.0f, 0.0f };
};

/** Where a tank was over one attempt at a level, to show earlier attempts beside a replay. */
class GhostTrack
{
public:
	static constexpr float Interval = 0.05f;

	void Add(const float InTime, const Vec2f& InPosition)
	{
		if (Samples.IsEmpty() || InTime - Samples[Samples.Size() - 1].Time >= Interval)
		{
			Samples.PushBack({ InTime, InPosition });
		}
	}

	/** Null before the first sample and after the attempt ended. */
	const GhostSample* Find(const float InTime) const
	{
		if (Samples.IsEmpty() || InTime < Samples[0].Time || InTime > Samples[Samples.Size() - 1].Time + Interval)
		{
			return nullptr;
		}
		std::size_t Low{ 0 };
		std::size_t High{ Samples.Size() - 1 };
		while (Low < High)
		{
			const std::size_t Middle{ (Low + High + 1) / 2 };
			if (Samples[Middle].Time <= InTime)
			{
				Low = Middle;
			}
			else
			{
				High = Middle - 1;
			}
		}
		return &Samples[Low];
	}

	bool IsEmpty() const { return Samples.IsEmpty(); }

private:
	TArray<GhostSample> Samples;
};
} // namespace game::model
