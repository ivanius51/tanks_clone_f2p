#pragma once

#include "math/CCGeometry.h"

#include "core/ObjectEnums.h"
#include "game/objects/GameObjectFwd.h"

namespace game
{
class Tank;
class Wall;
namespace model
{
	struct Vec2f;
}

/** What the AI asks about the world: where the player and the enemies are, and which way to try next. */
class AiQueries
{
public:
	static Tank* FindPlayer();
	// The player as seen by InObserver: a player hiding in cover is seen only from close up, or after shooting.
	static Tank* FindVisiblePlayer(const Tank& InObserver);
	static Tank* FindNearestEnemy(const model::Vec2f& InFrom);
	static Tank* FindNearestEnemy(const cocos2d::Vec2& InFrom);
	static Wall* FindBase();
	static GameObject* FindBreakableAhead(const Tank& InOwner, float InRange);
	static ECommandType MoveAlongPath(const Tank& InOwner, const cocos2d::Vec2& InTarget, int InBreakCost);
	static ECommandType MoveAlongPath(const Tank& InOwner, const model::Vec2f& InTarget, int InBreakCost);
	static ECommandType MoveAlongMajorAxis(const model::Vec2f& InDelta);
	static ECommandType MoveAlongMajorAxis(const cocos2d::Vec2& InDelta);
	static ECommandType MoveAlongMinorAxis(const model::Vec2f& InDelta);
	static ECommandType MoveAlongMinorAxis(const cocos2d::Vec2& InDelta);

	static ECommandType RandomMove();
};
} // namespace game
