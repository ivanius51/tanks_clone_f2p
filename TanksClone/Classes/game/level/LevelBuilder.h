#pragma once

#include "game/level/LevelLoader.h"
#include "game/objects/GameObjectFwd.h"
#include "model/base/MathTypesFwd.h"
#include "ports/IViewFactory.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game
{
class BattleDirector;
}

namespace game::model
{
class ResourceId;
}

namespace game
{
class Wall;

/**
 * Builds a level's map into the world a little at a time: one tile, then one extra object, per Step. It places walls,
 * crates, buildings and props, and notes where the player and the enemies start. The view hooks (what a wall also needs
 * on screen) come in as callbacks. Engine free.
 */
class LevelBuilder
{
public:
	LevelBuilder(const LevelData& InLevel, std::string InTileset, ports::FViewLayer InWorld, BattleDirector& InDirector)
		: Level(InLevel)
		, Tileset(std::move(InTileset))
		, World(InWorld)
		, Director(InDirector)
	{
	}

	/** Called for every wall just made, for what the view adds to it (merging). */
	TFunction<void(Wall&)> OnWallBuilt;
	/** Called when the base wall is destroyed. */
	TFunction<void()> OnBaseLost;

	/** Builds the next piece; false once everything is built. */
	bool Step();
	/** 0 to 1: how much of the map is built. */
	float GetProgress() const;

	model::Vec2f GetPlayerSpawn() const { return PlayerSpawn; }
	const TMap<char, TArray<model::Vec2f>>& GetEnemySpawns() const { return EnemySpawns; }

private:
	/** Unbreakable blocks under the big decor objects (rocks, bushes), so tanks and bullets cannot pass through their feet. */
	void PlaceDecorBlockers();
	GameObjectState* SpawnWall(const model::ResourceId& InConfig, const model::Vec2f& InPosition);

	const LevelData& Level;
	std::string Tileset;
	ports::FViewLayer World;
	BattleDirector& Director;
	int BuildIndex{ 0 };
	bool bDecorBlocked{ false };
	model::Vec2f PlayerSpawn;
	TMap<char, TArray<model::Vec2f>> EnemySpawns;
};
} // namespace game
