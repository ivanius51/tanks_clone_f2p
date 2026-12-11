#include "game/level/LevelSimulation.h"

#include <cmath>

#include "core/GameContext.h"
#include "core/GameConstants.h"
#include "core/ResourceIds.h"
#include "model/base/Log.h"
#include "model/combat/GameEvents.h"
#include "services/ConfigRefs.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "game/control/PlayerInputController.h"
#include "game/objects/Vehicle.h"
#include "services/MusicManager.h"
#include "services/ResourceManager.h"
#include "services/StringsManager.h"
#include "services/UpgradeManager.h"
#include "core/GameSession.h"
#include "game/level/BattleDirector.h"
#include "model/combat/LevelOutcome.h"
#include "model/progression/DifficultyBook.h"
#include "model/base/ConfigNode.h"
#include "model/base/ResourceId.h"

namespace game
{
void LevelSimulation::Start(StartInfo InInfo)
{
	Info = std::move(InInfo);
	// Calls made before this level (the log lives as long as the process in headless runs) are not this level's.
	AllyCallsSeen = GameContext::Get<model::GameEvents>().GetCount("ally.called");
	Info.Director->LoadDrops();
	Spawner.Reset(new EnemySpawner(Info.World, Info.Playfield, *Info.Level, *Info.EnemySpawns));
	Spawner->OnSpawned = [this](Vehicle& InEnemy)
	{
		Info.Director->SetUpEnemy(InEnemy, true);
	};
	if (!Info.Level->Script.IsEmpty())
	{
		Script = MakeUnique<SceneScript>(Info.Level->Script, Info.Level->GetRowCount(), [this](const std::string& InText)
			{ Info.ShowBanner(GameContext::Get<StringsManager>().GetString(InText)); });
		Script->SetCounterSource([this](const std::string& InName)
			{
					const model::GameSession& Session = *Info.Session;
					const TMap<FPersistentString, int> Counters = { { "kills", Session.Kills }, { "defeated", Session.Defeated }, { "pickups", Session.DropsPicked }, { "wave", Session.WaveNumber } };
					auto* const Found = Counters.Find(InName);
					return Found ? *Found : 0; });
		Script->SetInputLockHandler([](const bool bInLocked)
			{ GameContext::Get<PlayerInputController>().SetLocked(bInLocked); });
		Script->SetPlayerSource([this]() -> const Vehicle*
			{ return Info.GetPlayer(); });
		Script->SetEndLevelHandler([this](const bool bInWon)
			{ Info.EndLevel(bInWon); });
	}
	Spawner->OnWaveStarted = [this](const int InWave, const int InWaveCount)
	{
		Info.Session->WaveNumber = InWave;
		Info.Session->WaveCount = InWaveCount;
		if (InWaveCount > 1 && InWave == InWaveCount)
		{
			GameContext::Get<MusicManager>().Request(model::MusicMood::Intense);
		}
		if (InWaveCount > 1)
		{
			Info.ShowBanner(GameContext::Get<StringsManager>().GetString("WAVE_WORD") + " " + std::to_string(InWave) + "/" + std::to_string(InWaveCount));
		}
	};
}

Vehicle* LevelSimulation::SpawnPlayer(const ports::FViewLayer InWorld, const model::RectF& InBounds, const model::Vec2f& InPosition, const float InHealthShare, const float InAmmoShare)
{
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(InPosition));
	const std::string_view Path = GameContext::Get<ResourceManager>().ResolvePath(ids::configs::PlayerTank, model::ResourceKind::Config).View();
	auto NewPlayer = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(Path, InWorld, Overrides);
	if (!NewPlayer)
	{
		model::Log::Error("LevelSimulation: could not create the player tank");
		return nullptr;
	}
	NewPlayer->SetBounds(InBounds);
	GameContext::Get<UpgradeManager>().ApplyTo(*NewPlayer);
	if (InHealthShare < 1.0f)
	{
		NewPlayer->SetHealth(static_cast<int>(std::ceil(NewPlayer->GetMaxHealth() * InHealthShare)));
	}
	if (InAmmoShare < 1.0f && !NewPlayer->HasUnlimitedAmmo())
	{
		NewPlayer->SetAmmo(static_cast<int>(std::ceil(NewPlayer->GetMaxAmmo() * InAmmoShare)));
	}
	return NewPlayer.Get();
}

Vehicle* LevelSimulation::SpawnAlly(const ports::FViewLayer InWorld, const model::RectF& InBounds, const model::Vec2f& InPosition)
{
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(InPosition));
	const std::string_view Path = GameContext::Get<ResourceManager>().ResolvePath(ids::configs::AllyTank, model::ResourceKind::Config).View();
	auto NewAlly = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(Path, InWorld, Overrides);
	if (!NewAlly)
	{
		model::Log::Error("LevelSimulation: could not create the ally tank");
		return nullptr;
	}
	NewAlly->SetBounds(InBounds);
	return NewAlly.Get();
}

void LevelSimulation::BeginFrame()
{
	GameContext::Get<PhysicsManager>().BeginFrame();
}

float LevelSimulation::GetWorldScale() const
{
	return GameContext::Get<ObjectsFactory>().GetWorldTimeScale();
}

void LevelSimulation::UpdateObjects(const float InDelta)
{
	GameContext::Get<ObjectsFactory>().UpdateAll(InDelta);
}

void LevelSimulation::UpdateAllyCalls()
{
	const int Calls = GameContext::Get<model::GameEvents>().GetCount("ally.called");
	if (Calls <= AllyCallsSeen)
	{
		return;
	}
	// An ally who fights already is the answer to the call; a dying one is not.
	Vehicle* const Existing = GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(AllyName.View()).Get();
	if (Existing && !Existing->IsDestroying())
	{
		AllyCallsSeen = Calls;
		return;
	}
	// With no player, or no free tile beside the player, the call waits for the next frame.
	const Vehicle* const Player = Info.GetPlayer ? Info.GetPlayer() : nullptr;
	if (!Player)
	{
		return;
	}
	for (const model::Vec2f Step : { model::Vec2f(1.0f, 0.0f), model::Vec2f(-1.0f, 0.0f), model::Vec2f(0.0f, 1.0f), model::Vec2f(0.0f, -1.0f), model::Vec2f(1.0f, 1.0f), model::Vec2f(-1.0f, 1.0f), model::Vec2f(1.0f, -1.0f), model::Vec2f(-1.0f, -1.0f) })
	{
		const model::Vec2f Point = Player->GetPosition() + Step * TileSize;
		if (Info.Playfield.Contains(Point) && EnemySpawner::IsPointFree(Point))
		{
			GameContext::Get<ObjectsFactory>().PlaySpawnFlash(Info.World, Point);
			SpawnAlly(Info.World, Info.Playfield, Point);
			AllyCallsSeen = Calls;
			return;
		}
	}
}

bool LevelSimulation::UpdateRules(const float InWorldDelta)
{
	UpdateAllyCalls();
	bool bWon = false;
	if (Spawner)
	{
		Spawner->Update(InWorldDelta);
		bWon = Spawner->IsDone();
	}
	if (Script)
	{
		Script->Update(InWorldDelta);
	}
	return bWon;
}
} // namespace game
