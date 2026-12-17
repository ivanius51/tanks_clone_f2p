#pragma once

#include <cstddef>
#include <utility>

#include "templates/TContainers.h"

namespace game::model
{
/** One wave as the schedule needs it: when it starts, how fast and how many at once, and how many each spawner sends. */
struct WaveRule
{
	float Delay{ 0.0f };
	float Interval{ 0.0f };
	int MaxAlive{ 1 };
	/** Spawner letter and the number of enemies it sends. */
	TArray<std::pair<char, int>> Entries;
};

/**
 * The timing of a level's waves, with no objects: wait the delay, let enemies out one by one while fewer than the
 * most are alive, wait until the wave is destroyed, then go to the next. The owner asks which spawner is next,
 * tries to place an enemy, and tells the schedule what came of it.
 */
class WaveSchedule
{
public:
	enum class EState
	{
		Delay,
		Spawning,
		WaitClear,
		Done
	};

	struct StepResult
	{
		/** A wave began in this step (1-based number). */
		int StartedWave{ 0 };
		/** An enemy is due: call PeekSpawner, then Commit or Skip. */
		bool bSpawnDue{ false };
	};

	void Configure(const TArray<WaveRule>& InWaves);

	StepResult Step(float InDelta, int InAlive);

	/** The spawner whose enemy is due next. */
	char PeekSpawner() const { return Queue.Back(); }
	/** An enemy is on its way (its spawn flash plays): it counts as alive and the interval starts again. */
	void Commit();
	/** The spawner could not send an enemy; it is dropped from the wave. */
	void Skip();
	/** The announced enemy has appeared (bInPlaced) or its point was taken meanwhile, so it comes later. */
	void Arrived(bool bInPlaced, char InSpawner);
	/** One more enemy of the spawner, e.g. to replace a lost one; wakes a finished wave. */
	void AddReplacement(char InSpawner);

	EState GetState() const { return State; }
	bool IsFinished() const { return State == EState::WaitClear || State == EState::Done; }
	bool IsDone() const { return State == EState::Done; }
	int GetWaveCount() const { return static_cast<int>(Waves.Size()); }
	int GetPending() const { return Pending; }

private:
	void StartWave();

	TArray<WaveRule> Waves;
	TArray<char> Queue;
	EState State{ EState::Done };
	std::size_t WaveIndex{ 0 };
	int Pending{ 0 };
	float Timer{ 0.0f };
};
} // namespace game::model
