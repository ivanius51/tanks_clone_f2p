#include "game/level/LevelSimulation.h"

#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"

namespace game
{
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
