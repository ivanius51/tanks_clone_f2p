#include "game/level/LevelSimulation.h"

#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "game/control/PlayerInputController.h"
#include "game/objects/Vehicle.h"
#include "services/MusicManager.h"
#include "services/StringsManager.h"

namespace game
{
void LevelSimulation::Start(StartInfo InInfo)
{
	Info = std::move(InInfo);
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

bool LevelSimulation::UpdateRules(const float InWorldDelta)
{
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
