#pragma once

#include <algorithm>
#include <cstdint>

#include "templates/TContainers.h"

namespace game::model
{
/**
 * Remembers who overlapped a trigger last frame, so that entering and leaving are events and not a state polled forever.
 * The owner passes the keys (object ids) that overlap now; a key is a stable id of the other object.
 */
class OverlapTracker
{
public:
	/** Fills the keys that began overlapping and the keys that stopped since the previous call. */
	void Update(const TArray<std::uint64_t>& InCurrent, TArray<std::uint64_t>& OutEntered, TArray<std::uint64_t>& OutExited)
	{
		OutEntered.Clear();
		OutExited.Clear();
		for (const std::uint64_t Key : InCurrent)
		{
			if (!Contains(Inside, Key))
			{
				OutEntered.PushBack(Key);
			}
		}
		for (const std::uint64_t Key : Inside)
		{
			if (!Contains(InCurrent, Key))
			{
				OutExited.PushBack(Key);
			}
		}
		Inside = InCurrent;
	}

	bool IsInside(const std::uint64_t InKey) const { return Contains(Inside, InKey); }
	void Reset() { Inside.Clear(); }

private:
	static bool Contains(const TArray<std::uint64_t>& InKeys, const std::uint64_t InKey)
	{
		return std::find(InKeys.begin(), InKeys.end(), InKey) != InKeys.end();
	}

	TArray<std::uint64_t> Inside;
};
} // namespace game::model
