#pragma once

#include <string>
#include <string_view>

#include "game/level/EnemySpawner.h"
#include "model/base/MathTypesFwd.h"
#include "ports/IViewFactory.h"
#include "game/level/SceneScript.h"
#include "game/objects/GameObjectFwd.h"
#include "model/combat/DropRoller.h"
#include "templates/TContainers.h"
#include "templates/TUniquePtr.h"

namespace game
{
struct LevelData;
}

namespace game::model
{
struct GameSession;
}

namespace game
{
/** What the director works on; everything belongs to the game scene. */
struct BattleContext
{
	ports::FViewLayer World;
	const model::RectF* Playfield{ nullptr };
	model::GameSession* Session{ nullptr };
	const LevelData* Level{ nullptr };
	TUniquePtr<EnemySpawner>* Spawner{ nullptr };
	TUniquePtr<SceneScript>* Script{ nullptr };
	const bool* bFinished{ nullptr };
	bool bTestRun{ false };
	bool bCustom{ false };
};

/** What happens to enemies and loot during a level: kill rewards, split parts, drops, crates and pickups. */
class BattleDirector
{
public:
	void Init(const BattleContext& InContext) { Context = InContext; }
	void LoadDrops();
	/** Takes charge of a new enemy: difficulty, callbacks and what its death gives. */
	void SetUpEnemy(Vehicle& InEnemy, bool bInCountsForWin);
	/** Coins for the team, credited to the seat too when a seated player earned them. */
	void AddCoins(int InCoins, int InSeat);
	void SpawnCrate(const model::Vec2f& InPosition, std::string_view InContents);
	/** A building falls apart at once; when it does, what is inside (its contents, or a roll of its drop table) lies where it stood. */
	void SpawnBuilding(std::string_view InConfigPath, const model::Vec2f& InCenter);
	/** Launches the waiting parts of dead carriers. */
	void Update(float InDelta);

private:
	void SpawnContainer(std::string_view InConfigPath, const model::Vec2f& InPosition, std::string_view InContents);
	/** A dead carrier's bay: it launches its parts one after another from behind the wreck, the next only when the previous has driven clear. */
	struct DroneBay
	{
		std::string Config;
		model::Vec2f Position;
		model::Vec2f Back;
		int Remaining{ 0 };
		float Waited{ 0.0f };
		THandle<Vehicle> Last;
	};

	void OnEnemyKilled(GameObjectState& InEnemy, bool bInCountsForWin);
	void DropPickup(const Vehicle& InEnemy);
	void SpawnPickup(std::string_view InConfig, const model::Vec2f& InPosition);
	void SpawnSplitParts(const Vehicle& InEnemy);
	void SpawnBeside(const Vehicle& InEnemy, std::string_view InConfig, int InCount, float InSpacingTiles);

	BattleContext Context;
	model::DropRoller Drops;
	TArray<DroneBay> DroneBays;
};
} // namespace game
