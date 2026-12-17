#include "model/combat/WaveSchedule.h"

#include <algorithm>

#include "model/base/Random.h"

namespace game::model
{

void WaveSchedule::Configure(const TArray<WaveRule>& InWaves)
{
	Waves = InWaves;
	Queue.Clear();
	WaveIndex = 0;
	Pending = 0;
	Timer = 0.0f;
	State = Waves.IsEmpty() ? EState::Done : EState::Delay;
}

WaveSchedule::StepResult WaveSchedule::Step(const float InDelta, const int InAlive)
{
	StepResult Result;
	if (State == EState::Done)
	{
		return Result;
	}

	const WaveRule& Current{ Waves[WaveIndex] };
	Timer += InDelta;

	switch (State)
	{
	case EState::Delay:
		if (Timer >= Current.Delay)
		{
			StartWave();
			Result.StartedWave = static_cast<int>(WaveIndex) + 1;
		}
		break;

	case EState::Spawning:
		if (Queue.IsEmpty() && Pending == 0)
		{
			State = EState::WaitClear;
		}
		else if (Timer >= Current.Interval && !Queue.IsEmpty() && InAlive + Pending < Current.MaxAlive)
		{
			Result.bSpawnDue = true;
		}
		break;

	case EState::WaitClear:
		if (InAlive == 0 && Pending == 0)
		{
			++WaveIndex;
			Timer = 0.0f;
			State = WaveIndex < Waves.Size() ? EState::Delay : EState::Done;
		}
		break;

	default:
		break;
	}
	return Result;
}

void WaveSchedule::StartWave()
{
	const WaveRule& Current{ Waves[WaveIndex] };
	Queue.Clear();
	for (const auto& Entry : Current.Entries)
	{
		Queue.Insert(Queue.end(), std::max(0, Entry.second), Entry.first);
	}
	for (int Index = static_cast<int>(Queue.Size()) - 1; Index > 0; --Index)
	{
		std::swap(Queue[Index], Queue[GameRandom().Int(0, Index)]);
	}
	State = EState::Spawning;
	Timer = Current.Interval;
}

void WaveSchedule::Commit()
{
	Queue.PopBack();
	Timer = 0.0f;
	++Pending;
}

void WaveSchedule::Skip()
{
	Queue.PopBack();
}

void WaveSchedule::Arrived(const bool bInPlaced, const char InSpawner)
{
	--Pending;
	if (!bInPlaced)
	{
		Queue.PushBack(InSpawner);
	}
}

void WaveSchedule::AddReplacement(const char InSpawner)
{
	if (Waves.IsEmpty())
	{
		return;
	}
	Queue.PushBack(InSpawner);
	if (State != EState::Spawning)
	{
		WaveIndex = std::min(WaveIndex, Waves.Size() - 1);
		State = EState::Spawning;
		Timer = Waves[WaveIndex].Interval;
	}
}

} // namespace game::model
