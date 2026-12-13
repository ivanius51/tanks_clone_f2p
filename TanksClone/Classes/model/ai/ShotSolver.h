#pragma once

#include "model/base/MathTypes.h"

namespace game::model
{
/** One shot to judge: fired along Direction after the turn and the reload, at a target that keeps its velocity. */
struct ShotQuery
{
	Vec2f Shooter;
	Vec2f Direction;
	Vec2f Target;
	Vec2f TargetVelocity;
	float TurnSeconds{ 0.0f };
	float ReloadSeconds{ 0.0f };
	float Muzzle{ 0.0f };
	float ShellSpeed{ 0.0f };
	float HalfWidth{ 0.0f };
};

struct ShotSolution
{
	bool bHits{ false };
	/** From now until the shell reaches the target. */
	float Seconds{ 0.0f };
	/** Sideways distance between the shell and the target's centre at that moment. */
	float Miss{ 0.0f };
};

class ShotSolver
{
public:
	static ShotSolution Solve(const ShotQuery& InQuery);
	/** Seconds until a moving shell reaches a tank of InRadius, negative when it passes by or flies away. */
	static float ImpactSeconds(const Vec2f& InPosition, float InRadius, const Vec2f& InShellPosition, const Vec2f& InShellVelocity);
};
} // namespace game::model
