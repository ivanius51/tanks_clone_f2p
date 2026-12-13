#pragma once

#include "core/ObjectEnums.h"
#include "game/objects/GameObjectFwd.h"
#include "model/physics/GridPath.h"
#include "templates/TContainers.h"

namespace game::model
{
class Random;
}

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
	/** The nearest enemy; InPreferred (the current target) is kept while it is not much farther, so the bot does not flip between two enemies. */
	static Vehicle* FindNearestEnemy(const model::Vec2f& InFrom, const Vehicle* InPreferred = nullptr);
	static Wall* FindBase();
	// The first solid wall on the line of fire within InRange (stone included), and how far it is.
	static Wall* FindSolidAhead(const Vehicle& InOwner, float InRange, float& OutDistance);
	static Wall* FindSolidFrom(const model::Vec2f& InFrom, const model::Vec2f& InDirection, float& OutDistance);
	/** Sideways offset (units, left of the step) at which the next shot cuts a breakable wall of the step, 0 when the centre line is the one. */
	static float ClearingLane(const Vehicle& InOwner, const model::Vec2f& InStep);
	// Whether a shot ahead is stopped by a wall the active weapon cannot break before it covers InDistance.
	static bool IsShieldedAhead(const Vehicle& InOwner, float InDistance);
	// Whether a tank of the owner's team stands in the line of fire within InRange, no further than the first solid wall; InTolerance is the sideways reach.
	static bool IsAllyAhead(const Vehicle& InOwner, float InRange, float InTolerance);
	static GameObjectState* FindBreakableAhead(const Vehicle& InOwner, float InRange);
	// The path grid cell a point is in, counted from the owner's playfield corner.
	static model::GridCell CellAt(const Vehicle& InOwner, const model::Vec2f& InPoint);
	// What the path finder sees: every cell with solid wall (or wreck) inside it, from the walls' real cells, not their centres.
	static model::GridPath BuildPathGrid(const Vehicle& InOwner);
	static TArray<model::GridCell> FindPath(const Vehicle& InOwner, const model::Vec2f& InTarget, int InBreakCost);
	/** The move that takes the tank one step along InPath (the cells after its own); Undefined when the path is empty. */
	static ECommandType StepAlongPath(const Vehicle& InOwner, const TArray<model::GridCell>& InPath, bool bInCentre, ECommandType InPrevious);
	static ECommandType MoveAlongPath(const Vehicle& InOwner, const model::Vec2f& InTarget, int InBreakCost, bool bInCentre = false, ECommandType InPrevious = ECommandType::Undefined);
	static ECommandType MoveAlongMajorAxis(const model::Vec2f& InDelta);
	static ECommandType MoveAlongMinorAxis(const model::Vec2f& InDelta);

	static ECommandType RandomMove();
	/** From a sequence of the caller's own: a controller outside the simulation (the bot) must not use the game's. */
	static ECommandType RandomMove(model::Random& InOutRandom);
};
} // namespace game
