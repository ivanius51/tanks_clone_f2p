#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory_resource>

#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TTemplateHelper.h"

namespace game::model
{
class SimulationClock;
}

namespace game::model
{
using FScheduleHandle = TStrongType<std::uint32_t, struct ScheduleHandleTag>;

class Scheduler : public FNonCopyableNonMovable
{
	std::uint32_t LastRunCount{ 0 };
	TOptional<std::uint32_t> RunLimit;

public:
	using Callback = TFunction<void()>;
	using Handle = FScheduleHandle;

	explicit Scheduler(std::pmr::memory_resource* InResource = std::pmr::get_default_resource())
		: Pending(InResource)
	{
	}

	/**
	 * Gameplay events by timestamp: At() takes a time of the SimulationClock gameplay time, After() a delay from now.
	 * With a clock set the scheduler follows it (time scale, skips); without one it counts the ticks itself.
	 */
	void SetClock(const SimulationClock* InClock);
	/** How many events the last Tick ran: the frame budget makes this vary, so a replay keeps it. */
	std::uint32_t GetLastRunCount() const { return LastRunCount; }
	/** The next ticks run at most this many due events, whatever the budget says (playback); no value restores the budget. */
	void SetRunLimit(const TOptional<std::uint32_t>& InLimit) { RunLimit = InLimit; }
	double GetNow() const;
	Handle At(double InTime, Callback InCallback);
	Handle After(float InDelay, Callback InCallback);
	Handle Schedule(float InDelay, Callback InCallback);
	Handle NextFrame(Callback InCallback);
	bool Cancel(Handle InHandle);
	/** Moves a pending event to a new timestamp; false when it already ran or was cancelled. */
	bool Reschedule(Handle InHandle, double InNewTime);
	bool Postpone(Handle InHandle, float InDelay);
	bool GetTime(Handle InHandle, double& OutTime) const;
	void Clear();

	/** The tickable-manager entry: counts its own time from the frame times (milliseconds) and runs what is due. */
	void Tick(float InDeltaMs, std::chrono::microseconds InBudget);
	/** Runs what is due; with a budget it stops after the callback that used it up (at least one runs), the rest stay due. */
	void RunDue(double InNow, std::chrono::microseconds InBudget = std::chrono::microseconds::max());
	std::size_t GetPendingCount() const;

private:
	struct Entry
	{
		Handle Id;
		double Time{ 0.0 };
		Callback Action;
	};

	TArray<Entry> Pending;
	std::uint32_t NextId{ 1U };
	double LastNow{ 0.0 };
	const SimulationClock* Clock{ nullptr };
	double TickedSeconds{ 0.0 };
};
} // namespace game::model