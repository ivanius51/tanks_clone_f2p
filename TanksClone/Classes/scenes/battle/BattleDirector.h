#pragma once

#include <string>
#include <string_view>

#include "cocos2d.h"

#include "core/GameSession.h"
#include "game/level/EnemySpawner.h"
#include "game/level/LevelLoader.h"
#include "game/level/SceneScript.h"
#include "game/objects/GameObjectFwd.h"
#include "model/combat/DropRoller.h"
#include "templates/TContainers.h"
#include "templates/TUniquePtr.h"

namespace game::view::cocos
{
/** What the director works on; everything belongs to the game scene. */
struct BattleContext
{
	cocos2d::Node* World = nullptr;
	const cocos2d::Rect* Playfield = nullptr;
	model::GameSession* Session = nullptr;
	const LevelData* Level = nullptr;
	TUniquePtr<EnemySpawner>* Spawner = nullptr;
	TUniquePtr<SceneScript>* Script = nullptr;
	const bool* bFinished = nullptr;
	bool bTestRun = false;
	bool bCustom = false;
};

/** What happens to enemies and loot during a level: kill rewards, split parts, drops, crates and pickups. */
class BattleDirector
{
public:
	void Init(const BattleContext& InContext) { Context = InContext; }
	void LoadDrops();
	/** Takes charge of a new enemy: difficulty, callbacks and what its death gives. */
	void SetUpEnemy(Vehicle& InEnemy, bool bInCountsForWin);
	void SpawnCrate(const cocos2d::Vec2& InPosition, std::string_view InContents);
	/** A building falls apart at once; when it does, what is inside (its contents, or a roll of its drop table) lies where it stood. */
	void SpawnBuilding(std::string_view InConfigPath, const cocos2d::Vec2& InCenter);
	/** Launches the waiting parts of dead carriers. */
	void Update(float InDelta);

private:
	void SpawnContainer(std::string_view InConfigPath, const cocos2d::Vec2& InPosition, std::string_view InContents);
	/** A dead carrier's bay: it launches its parts one after another from behind the wreck, the next only when the previous has driven clear. */
	struct DroneBay
	{
		std::string Config;
		cocos2d::Vec2 Position;
		cocos2d::Vec2 Back;
		int Remaining = 0;
		float Waited = 0.0f;
		THandle<Vehicle> Last;
	};

	void OnEnemyKilled(GameObjectState& InEnemy, bool bInCountsForWin);
	void DropPickup(const Vehicle& InEnemy);
	void SpawnPickup(std::string_view InConfig, const cocos2d::Vec2& InPosition);
	void SpawnSplitParts(const Vehicle& InEnemy);
	void SpawnBeside(const Vehicle& InEnemy, std::string_view InConfig, int InCount, float InSpacingTiles);

	BattleContext Context;
	model::DropRoller Drops;
	TArray<DroneBay> DroneBays;
};
} // namespace game::view::cocos
