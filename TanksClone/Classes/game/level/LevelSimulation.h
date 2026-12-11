#pragma once

#include <string>

#include "game/level/EnemySpawner.h"
#include "game/objects/GameObjectFwd.h"
#include "game/level/SceneScript.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TUniquePtr.h"

namespace game
{
class BattleDirector;
}

namespace game::model
{
class LevelOutcome;
struct GameSession;
}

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

	/** What the level needs from outside to start: where it is, who watches it, and what the view does for it. */
	struct StartInfo
	{
		ports::FViewLayer World;
		model::RectF Playfield;
		const LevelData* Level = nullptr;
		const TMap<char, TArray<model::Vec2f>>* EnemySpawns = nullptr;
		model::GameSession* Session = nullptr;
		BattleDirector* Director = nullptr;
		/** Shows a line of text to the player (level name, waves, script captions); the text is already translated. */
		TFunction<void(const std::string&)> ShowBanner;
		/** The player's tank, or null. */
		TFunction<const Vehicle*()> GetPlayer;
		/** The level script ended the level: won or lost. */
		TFunction<void(bool)> EndLevel;
	};

	/** Scales the waves by the difficulty, then makes the spawner and the script and wires them to the session and the director. */
	void Start(StartInfo InInfo);

	/**
	 * Creates the player's tank at the position: upgrades applied, health and ammo cut to the given shares of the maximum
	 * (a level lost before wears the tank down). Null when the tank could not be made. The caller reacts to its death.
	 */
	Vehicle* SpawnPlayer(ports::FViewLayer InWorld, const model::RectF& InBounds, const model::Vec2f& InPosition, float InHealthShare, float InAmmoShare);
	/** The computer-driven friend of the player: a tank of the player's team whose own bot brain drives it. */
	Vehicle* SpawnAlly(ports::FViewLayer InWorld, const model::RectF& InBounds, const model::Vec2f& InPosition);

	/** Starts the physics frame. */
	void BeginFrame();
	/** How fast the world runs now (slow motion). */
	float GetWorldScale() const;
	/** Updates every object by the real frame time (each applies the world scale itself). */
	void UpdateObjects(float InDelta);
	/** Waves and the script, by world time; the level is won when the spawner has nothing left. Returns true when this call won it. */
	bool UpdateRules(float InWorldDelta);
	/** Puts the ally beside the player when an ally pickup was collected since the last call, if no ally fights already. */
	void UpdateAllyCalls();

private:
	StartInfo Info;
	int AllyCallsSeen = 0;
	TUniquePtr<EnemySpawner>& Spawner;
	TUniquePtr<SceneScript>& Script;
	model::LevelOutcome& Outcome;
};
} // namespace game
