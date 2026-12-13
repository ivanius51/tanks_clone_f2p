#include "model/base/Scheduler.h"

#include <algorithm>
#include <utility>
#include "model/base/SimulationClock.h"

namespace game::model
{

Scheduler::Handle Scheduler::At(const double InTime, Callback InCallback)
{
	const Handle Id{ NextId++ };
	const auto Position = std::upper_bound(Pending.begin(), Pending.end(), InTime, [](const double InValue, const Entry& InEntry)
		{ return InValue < InEntry.Time; });
	Pending.Insert(Position, { Id, InTime, std::move(InCallback) });
	return Id;
}

void Scheduler::SetClock(const SimulationClock* const InClock)
{
	Clock = InClock;
}

double Scheduler::GetNow() const
{
	return Clock ? Clock->GetNow() : LastNow;
}

Scheduler::Handle Scheduler::After(const float InDelay, Callback InCallback)
{
	return At(GetNow() + std::max(0.0f, InDelay), std::move(InCallback));
}

bool Scheduler::GetTime(const Handle InHandle, double& OutTime) const
{
	for (const Entry& Item : Pending)
	{
		if (Item.Id == InHandle)
		{
			OutTime = Item.Time;
			return true;
		}
	}
	return false;
}

bool Scheduler::Reschedule(const Handle InHandle, const double InNewTime)
{
	const auto Found = std::find_if(Pending.begin(), Pending.end(), [InHandle](const Entry& InEntry)
		{ return InEntry.Id == InHandle; });
	if (Found == Pending.end())
	{
		return false;
	}
	Callback Action{ std::move(Found->Action) };
	Pending.Erase(Found);
	const auto Position = std::upper_bound(Pending.begin(), Pending.end(), InNewTime, [](const double InValue, const Entry& InEntry)
		{ return InValue < InEntry.Time; });
	Pending.Insert(Position, { InHandle, InNewTime, std::move(Action) });
	return true;
}

bool Scheduler::Postpone(const Handle InHandle, const float InDelay)
{
	double Time{ 0.0 };
	return GetTime(InHandle, Time) && Reschedule(InHandle, Time + static_cast<double>(InDelay));
}

Scheduler::Handle Scheduler::Schedule(float InDelay, Callback InCallback)
{
	return After(InDelay, InCallback);
}

Scheduler::Handle Scheduler::NextFrame(Callback InCallback)
{
	return After(0.0f, InCallback);
}

bool Scheduler::Cancel(const Handle InHandle)
{
	const auto Found = std::find_if(Pending.begin(), Pending.end(), [InHandle](const Entry& InEntry)
		{ return InEntry.Id == InHandle; });
	if (Found == Pending.end())
	{
		return false;
	}
	Pending.Erase(Found);
	return true;
}

void Scheduler::Clear()
{
	Pending.Clear();
}

void Scheduler::Tick(const float InDeltaMs, const std::chrono::microseconds InBudget)
{
	if (Clock)
	{
		RunDue(Clock->GetNow(), InBudget);
		return;
	}
	if (InDeltaMs > 0.0f)
	{
		TickedSeconds += static_cast<double>(InDeltaMs / 1000.0f);
	}
	RunDue(TickedSeconds, InBudget);
}

void Scheduler::RunDue(const double InNow, const std::chrono::microseconds InBudget)
{
	LastNow = InNow;
	const auto Start{ std::chrono::steady_clock::now() };
	LastRunCount = 0;
	while (!Pending.IsEmpty() && Pending.AsVector().front().Time <= InNow && (!RunLimit.Has() || LastRunCount < RunLimit.Get()))
	{
		Callback Action{ std::move(Pending.AsVector().front().Action) };
		Pending.Erase(Pending.begin());
		Action();
		++LastRunCount;
		if (!RunLimit.Has() && InBudget != std::chrono::microseconds::max() && std::chrono::steady_clock::now() - Start >= InBudget)
		{
			break;
		}
	}
}

std::size_t Scheduler::GetPendingCount() const
{
	return Pending.Size();
}

} // namespace game::model
