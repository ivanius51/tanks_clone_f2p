#pragma once

#include <map>
#include <string>
#include <string_view>

#include "model/base/MathTypes.h"
#include "ports/IViewFactory.h"

#include "game/level/LevelLoader.h"
#include "model/base/Scheduler.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game
{
class Vehicle;

/**
 * Runs the waves of a level: for every wave it takes the listed spawners, lets each one
 * send its share of enemies (chosen from the spawner's pool: its allowed classes / enemies
 * minus the restrictions) and waits until the wave is destroyed before starting the next.
 */
class EnemySpawner
{
public:
	~EnemySpawner();
	EnemySpawner(ports::FViewLayer InWorld, const model::RectF& InBounds, const LevelData& InLevel,
		const TMap<char, TArray<model::Vec2f>>& InPoints);

	void Update(float InDelta);
	/** True when no solid object stands on the tile at the point: a tank may be put there. */
	static bool IsPointFree(const model::Vec2f& InPoint);

	bool IsFinished() const;
	int GetTotal() const;
	int GetSpawned() const;
	bool IsDone() const;
	void SendReplacement();
	int GetWaveCount() const;

	TFunction<void(Vehicle&)> OnSpawned;
	TFunction<void(int, int)> OnWaveStarted;

private:
	enum class State
	{
		Delay,
		Spawning,
		WaitClear,
		Done
	};

	int CountAliveEnemies() const;
	bool IsReserved(const model::Vec2f& InPoint) const;
	void FinishSpawn(const model::Vec2f& InPoint, std::string_view InEnemyId, char InSpawner);
	void StartWave();
	void TrySpawnNext();
	void SpawnAt(const model::Vec2f& InPoint, std::string_view InEnemyId);
	const TArray<std::string>& GetPool(char InSpawner);

	ports::FViewLayer World;
	model::RectF Bounds;
	LevelData Level;
	TMap<char, TArray<model::Vec2f>> Points;
	TMap<char, TArray<std::string>> Pools;

	State CurrentState{ State::Delay };
	size_t WaveIndex{ 0 };
	TArray<char> Queue;
	TArray<model::Vec2f> Reserved;
	int Spawned{ 0 };
	int Pending{ 0 };
	TArray<model::FScheduleHandle> SpawnHandles;
	float Timer{ 0.0f };
};
} // namespace game
