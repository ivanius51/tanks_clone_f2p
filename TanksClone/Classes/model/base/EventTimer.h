#pragma once

#include <algorithm>

namespace game::model
{
/**
 * A gameplay event stored as timestamps instead of a ticking counter: it starts at a gameplay time and finishes at
 * Start + Duration. Nothing runs each frame; ask it with the current SimulationClock time.
 * A fixed timer keeps its duration; a flexible one can be postponed or get a new duration (a stun that is extended).
 */
class EventTimer
{
public:
	enum class EFlex
	{
		Fixed,
		Flexible
	};

	explicit EventTimer(const EFlex InFlex = EFlex::Flexible)
		: Flex(InFlex)
	{
	}

	void Start(const double InNow, const float InDuration)
	{
		StartTime = InNow;
		FinishTime = InNow + std::max(0.0f, InDuration);
		bActive = true;
	}

	/** Starts with a known finish time (the event was announced with its end). */
	void StartUntil(const double InNow, const double InFinishTime)
	{
		StartTime = InNow;
		FinishTime = std::max(InNow, InFinishTime);
		bActive = true;
	}

	void Stop() { bActive = false; }

	bool Postpone(const float InDelay)
	{
		if (!bActive || Flex == EFlex::Fixed)
		{
			return false;
		}
		FinishTime = std::max(StartTime, FinishTime + static_cast<double>(InDelay));
		return true;
	}

	bool SetDuration(const float InDuration)
	{
		if (!bActive || Flex == EFlex::Fixed)
		{
			return false;
		}
		FinishTime = StartTime + std::max(0.0f, InDuration);
		return true;
	}

	bool IsActive(const double InNow) const { return bActive && InNow < FinishTime; }
	bool IsFinished(const double InNow) const { return bActive && InNow >= FinishTime; }
	float GetRemaining(const double InNow) const { return IsActive(InNow) ? static_cast<float>(FinishTime - InNow) : 0.0f; }
	float GetDuration() const { return static_cast<float>(FinishTime - StartTime); }
	/** 0 at the start, 1 at the finish. */
	float GetProgress(const double InNow) const
	{
		const double Total{ FinishTime - StartTime };
		if (!bActive || Total <= 0.0)
		{
			return bActive ? 1.0f : 0.0f;
		}
		return static_cast<float>(std::clamp((InNow - StartTime) / Total, 0.0, 1.0));
	}
	double GetStartTime() const { return StartTime; }
	double GetFinishTime() const { return FinishTime; }

private:
	EFlex Flex;
	bool bActive{ false };
	double StartTime{ 0.0 };
	double FinishTime{ 0.0 };
};
} // namespace game::model
