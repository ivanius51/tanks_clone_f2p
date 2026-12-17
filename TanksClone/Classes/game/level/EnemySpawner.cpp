#include "game/level/EnemySpawner.h"

#include <algorithm>
#include <iterator>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/level/EnemyCatalog.h"
#include "game/objects/Vehicle.h"
#include "game/ObjectsFactory.h"
#include "model/base/Log.h"
#include "model/base/Random.h"
#include "templates/TContainers.h"

namespace game
{

namespace
{
	constexpr float FlashDuration{ 0.5f };
	constexpr float DownDegrees{ 180.0f };
	// The check area is a bit smaller than the tile: walls that only touch the tile
	// (even with a corner) must not block the spawn point.
	constexpr float FreeAreaMargin{ 6.0f };

	template <typename T>
	void Shuffle(TArray<T>& InItems)
	{
		for (int Index = static_cast<int>(InItems.Size()) - 1; Index > 0; --Index)
		{
			std::swap(InItems[Index], InItems[model::GameRandom().Int(0, Index)]);
		}
	}
}

EnemySpawner::~EnemySpawner()
{
	if (!GameContext::Get().IsInitialized())
	{
		return;
	}
	for (const model::FScheduleHandle Handle : SpawnHandles)
	{
		GameContext::Get<model::Scheduler>().Cancel(Handle);
	}
}

EnemySpawner::EnemySpawner(const ports::FViewLayer InWorld, const model::RectF& InBounds, const LevelData& InLevel,
	const TMap<char, TArray<model::Vec2f>>& InPoints)
	: World(InWorld)
	, Bounds(InBounds)
	, Level(InLevel)
	, Points(InPoints)
{
	TArray<model::WaveRule> Rules;
	for (const Wave& Source : Level.Waves)
	{
		model::WaveRule Rule;
		Rule.Delay = Source.Delay;
		Rule.Interval = Source.Interval;
		Rule.MaxAlive = Source.MaxAlive;
		for (const WaveEntry& Entry : Source.Entries)
		{
			Rule.Entries.PushBack({ Entry.Spawner, Entry.Count });
		}
		Rules.PushBack(Rule);
	}
	Schedule.Configure(Rules);
}

bool EnemySpawner::IsFinished() const
{
	return Schedule.IsFinished();
}

int EnemySpawner::GetTotal() const
{
	return LevelLoader::GetTotalEnemies(Level);
}

int EnemySpawner::GetSpawned() const
{
	return Spawned;
}

bool EnemySpawner::IsDone() const
{
	return Schedule.IsDone();
}

void EnemySpawner::SendReplacement()
{
	if (Points.IsEmpty() || Level.Waves.IsEmpty())
	{
		return;
	}
	const auto PointIt{ Points.begin() + model::GameRandom().Int(0, static_cast<int>(Points.Size()) - 1) };
	Schedule.AddReplacement(PointIt->Key);
}

int EnemySpawner::GetWaveCount() const
{
	return Schedule.GetWaveCount();
}

void EnemySpawner::Update(const float InDelta)
{
	if (Schedule.IsDone())
	{
		return;
	}
	const model::WaveSchedule::StepResult Result{ Schedule.Step(InDelta, CountAliveEnemies()) };
	if (Result.StartedWave > 0 && OnWaveStarted)
	{
		OnWaveStarted(Result.StartedWave, GetWaveCount());
	}
	if (Result.bSpawnDue)
	{
		TrySpawnNext();
	}
}

void EnemySpawner::TrySpawnNext()
{
	const char CurrentSpawner{ Schedule.PeekSpawner() };

	const auto& Pool{ GetPool(CurrentSpawner) };
	const TArray<model::Vec2f>* const SpawnerPoints = Points.Find(CurrentSpawner);
	if (Pool.IsEmpty() || !SpawnerPoints)
	{
		model::Log::Error("EnemySpawner: spawner %c has nothing to send, skipped", CurrentSpawner);
		Schedule.Skip();
		return;
	}

	// Try the spawner's points in random order and take the first one that is free.
	TArray<model::Vec2f> CurrentPoints{ *SpawnerPoints };
	Shuffle(CurrentPoints);
	for (const auto& Point : CurrentPoints)
	{
		if (IsReserved(Point) || !IsPointFree(Point))
		{
			continue;
		}

		const std::string EnemyId{ Pool[model::GameRandom().Int(0, static_cast<int>(Pool.Size()) - 1)] };
		Schedule.Commit();
		Reserved.PushBack(Point);
		GameContext::Get<ObjectsFactory>().PlaySpawnFlash(World, Point);
		SpawnHandles.PushBack(GameContext::Get<model::Scheduler>().After(FlashDuration, [this, Point, EnemyId, CurrentSpawner]()
			{ FinishSpawn(Point, EnemyId, CurrentSpawner); }));
		return;
	}
}

bool EnemySpawner::IsReserved(const model::Vec2f& InPoint) const
{
	return std::find(Reserved.begin(), Reserved.end(), InPoint) != Reserved.end();
}

void EnemySpawner::FinishSpawn(const model::Vec2f& InPoint, std::string_view InEnemyId, const char InSpawner)
{
	Reserved.Erase(std::remove(Reserved.begin(), Reserved.end(), InPoint), Reserved.end());

	// Something drove onto the point during the flash: this enemy comes later instead.
	const bool bFree{ IsPointFree(InPoint) };
	Schedule.Arrived(bFree, InSpawner);
	if (bFree)
	{
		SpawnAt(InPoint, InEnemyId);
	}
}

const TArray<std::string>& EnemySpawner::GetPool(const char InSpawner)
{
	TArray<std::string>* const Found = Pools.Find(InSpawner);
	if (Found)
	{
		return *Found;
	}
	return Pools.InsertOrAssign(InSpawner, LevelLoader::ResolvePool(LevelLoader::GetRule(Level, InSpawner)));
}

int EnemySpawner::CountAliveEnemies() const
{
	int CurrentCount{ 0 };
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&CurrentCount](Vehicle& InObject)
		{
		if (InObject.GetTeam() == ETeam::Enemy && !InObject.IsDestroying())
		{
			++CurrentCount;
		} });
	return CurrentCount;
}

bool EnemySpawner::IsPointFree(const model::Vec2f& InPoint)
{
	const float Side{ TileSize - 2 * FreeAreaMargin };
	const model::RectF Area(InPoint.X - Side / 2, InPoint.Y - Side / 2, Side, Side);
	return !GameContext::Get<ObjectsFactory>().FindObjectIf<PhysicsObject>([&Area](PhysicsObject& InObject)
		{ return !InObject.IsPassable() && InObject.IsInWorld()
				 && Area.Intersects(InObject.GetCollisionRect()); });
}

void EnemySpawner::SpawnAt(const model::Vec2f& InPoint, std::string_view InEnemyId)
{
	const EnemyDef* Enemy{ GameContext::Get<EnemyCatalog>().Find(InEnemyId) };
	if (!Enemy)
	{
		return;
	}

	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ InPoint.X, InPoint.Y }));

	auto CurrentTank{ GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(Enemy->ConfigId.View(), World, Overrides) };
	if (!CurrentTank)
	{
		return;
	}

	++Spawned;
	CurrentTank->SetBounds(Bounds);
	CurrentTank->TurnTo(DownDegrees); // enemies come from the top
	if (OnSpawned)
	{
		OnSpawned(*CurrentTank);
	}
}

} // namespace game
