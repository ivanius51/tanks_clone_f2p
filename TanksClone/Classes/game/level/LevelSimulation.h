#pragma once

#include "game/level/EnemySpawner.h"
#include "game/level/SceneScript.h"
#include "model/combat/LevelOutcome.h"
#include "templates/TUniquePtr.h"

namespace game
{
/**
 * The rules of a running level that need no scene: the physics frame, the objects' update, and the spawner and
 * script that decide waves and the win. The scene (or a plain loop with no window) calls the three steps in this order
 * each frame and puts its own work (camera, bot, lights) between them. Engine free.
 */
class LevelSimulation
{
public:
	LevelSimulation(TUniquePtr<EnemySpawner>& InSpawner, TUniquePtr<SceneScript>& InScript, model::LevelOutcome& InOutcome)
		: Spawner(InSpawner)
		, Script(InScript)
		, Outcome(InOutcome)
	{
	}

	/** Starts the physics frame. */
	void BeginFrame();
	/** How fast the world runs now (slow motion). */
	float GetWorldScale() const;
	/** Updates every object by the real frame time (each applies the world scale itself). */
	void UpdateObjects(float InDelta);
	/** Waves and the script, by world time; the level is won when the spawner has nothing left. Returns true when this call won it. */
	bool UpdateRules(float InWorldDelta);

private:
	TUniquePtr<EnemySpawner>& Spawner;
	TUniquePtr<SceneScript>& Script;
	model::LevelOutcome& Outcome;
};
} // namespace game
