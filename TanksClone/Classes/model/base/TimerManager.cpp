#include "model/base/TimerManager.h"

#include <algorithm>
#include <utility>

#include "templates/TTimeBudget.h"
#include "model/base/SimulationClock.h"

namespace game::model
{

void TimerManager::SetClock(const SimulationClock* const InClock)
{
	Clock = InClock;
}

TimerManager::Handle TimerManager::After(const float InDelay, Callback InCallback)
{
	return Timed.At(Now + std::max(0.0f, InDelay), std::move(InCallback));
}

TimerManager::Handle TimerManager::Schedule(float InDelay, Callback InCallback)
{
	return After(InDelay, InCallback);
}

TimerManager::Handle TimerManager::RunSliced(const std::chrono::microseconds InBudget, Step InStep, Callback InOnDone)
{
	const Handle Id{ SlicedBit | NextSliced++ };
	Jobs.PushBack({ Id, InBudget, std::move(InStep), std::move(InOnDone) });
	return Id;
}

bool TimerManager::Cancel(const Handle InHandle)
{
	if ((InHandle.Value & SlicedBit) == 0U)
	{
		return Timed.Cancel(InHandle);
	}
	const auto Found = std::find_if(Jobs.begin(), Jobs.end(), [InHandle](const SlicedJob& InJob)
		{ return InJob.Id == InHandle; });
	if (Found == Jobs.end())
	{
		return false;
	}
	Jobs.Erase(Found);
	return true;
}

void TimerManager::Clear()
{
	Timed.Clear();
	Jobs.Clear();
}

void TimerManager::Tick(const float InDeltaMs, const std::chrono::microseconds InBudget)
{
	if (InDeltaMs > 0.0f)
	{
		Now += static_cast<double>(InDeltaMs / 1000.0f * (Clock ? Clock->GetTimeScale() : 1.0f));
	}
	const auto Start{ std::chrono::steady_clock::now() };
	const auto Remaining = [&]()
	{
		if (InBudget == UnlimitedBudget)
		{
			return UnlimitedBudget;
		}
		return std::max(std::chrono::microseconds(0), InBudget - std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - Start));
	};
	// Not within the frame budget: what is due runs now. A budget (real time) would put a timer off on a slow frame and make the same recorded game play differently from one machine and one run to the next; the budget is for the sliced jobs below.
	Timed.RunDue(Now);
	bool bFirst{ true };
	// Index-based: a callback may add or cancel jobs.
	for (std::size_t Index = 0; Index < Jobs.Size();)
	{
		const std::chrono::microseconds Left{ Remaining() };
		if (!bFirst && Left == std::chrono::microseconds(0))
		{
			break;
		}
		bFirst = false;
		const Handle Id{ Jobs[Index].Id };
		const std::chrono::microseconds Budget{ std::min(Jobs[Index].Budget, Left) };
		const bool bFinished = RunWithinBudget(Budget, [this, Id]()
			{
			const auto Found = std::find_if(Jobs.begin(), Jobs.end(), [Id](const SlicedJob& InJob) { return InJob.Id == Id; });
			return Found != Jobs.end() && Found->Work(); });
		const auto Found = std::find_if(Jobs.begin(), Jobs.end(), [Id](const SlicedJob& InJob)
			{ return InJob.Id == Id; });
		if (Found == Jobs.end())
		{
			continue;
		}
		if (!bFinished)
		{
			++Index;
			continue;
		}
		Callback Done{ std::move(Found->OnDone) };
		Jobs.Erase(Found);
		if (Done)
		{
			Done();
		}
	}
}

std::size_t TimerManager::GetPendingCount() const
{
	return Timed.GetPendingCount() + Jobs.Size();
}

} // namespace game::model
