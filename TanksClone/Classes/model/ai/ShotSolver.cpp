#include "model/ai/ShotSolver.h"

#include <algorithm>
#include <cmath>

namespace game::model
{

ShotSolution ShotSolver::Solve(const ShotQuery& InQuery)
{
	ShotSolution Result;
	const float Fire{ std::max(InQuery.TurnSeconds, InQuery.ReloadSeconds) };
	const Vec2f AtFire{ InQuery.Target + InQuery.TargetVelocity * Fire };
	const float Along{ (AtFire - InQuery.Shooter).Dot(InQuery.Direction) - InQuery.Muzzle };
	const float Closing{ InQuery.ShellSpeed - InQuery.TargetVelocity.Dot(InQuery.Direction) };
	if (Closing <= 0.0f || Along < -InQuery.HalfWidth)
	{
		return Result;
	}
	const float Flight{ std::max(0.0f, Along) / Closing };
	const Vec2f AtHit{ AtFire + InQuery.TargetVelocity * Flight };
	Result.Seconds = Fire + Flight;
	Result.Miss = std::fabs((AtHit - InQuery.Shooter).Cross(InQuery.Direction));
	Result.bHits = Result.Miss < InQuery.HalfWidth;
	return Result;
}

float ShotSolver::ImpactSeconds(const Vec2f& InPosition, const float InRadius, const Vec2f& InShellPosition, const Vec2f& InShellVelocity)
{
	const float SpeedSquared{ InShellVelocity.LengthSquared() };
	if (SpeedSquared <= 0.0f)
	{
		return -1.0f;
	}
	const float Time{ (InPosition - InShellPosition).Dot(InShellVelocity) / SpeedSquared };
	if (Time < 0.0f || (InShellPosition + InShellVelocity * Time).DistanceTo(InPosition) >= InRadius)
	{
		return -1.0f;
	}
	return Time;
}

} // namespace game::model
