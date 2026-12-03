#pragma once

#include "core/ObjectEnums.h"
#include "game/objects/GameObjectFwd.h"

namespace game
{
class Vehicle;
class Wall;
namespace model
{
	struct Vec2f;
}

/** What the AI asks about the world: where the player and the enemies are, and which way to try next. */
class AiQueries
{
public:
	static Vehicle* FindPlayer();
	// The player as seen by InObserver: a player hiding in cover is seen only from close up, or after shooting.
	static Vehicle* FindVisiblePlayer(const Vehicle& InObserver);
	static Vehicle* FindNearestEnemy(const model::Vec2f& InFrom);
	static Wall* FindBase();
	static GameObject* FindBreakableAhead(const Vehicle& InOwner, float InRange);
	static ECommandType MoveAlongPath(const Vehicle& InOwner, const model::Vec2f& InTarget, int InBreakCost);
	static ECommandType MoveAlongMajorAxis(const model::Vec2f& InDelta);
	static ECommandType MoveAlongMinorAxis(const model::Vec2f& InDelta);

	static ECommandType RandomMove();
};
} // namespace game
