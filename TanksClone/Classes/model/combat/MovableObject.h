#pragma once

#include "model/combat/ArcTurn.h"
#include "model/base/MathTypes.h"
#include "model/combat/TurnState.h"

namespace game::model
{
/** Engine-independent movement state of a movable object. */
class MovableObject
{
public:
	float GetSpeed() const { return MoveSpeed; }
	void SetSpeed(const float InSpeed) { MoveSpeed = InSpeed; }

	const Vec2f& GetDirection() const { return Direction; }
	/** Unit vector for a heading in degrees: 0 faces up (+Y), 90 faces right (+X). */
	void SetDirectionFromAngle(float InAngleDegrees);

	bool IsRunning() const { return bIsRunning; }
	void SetRunning(const bool bInRunning) { bIsRunning = bInRunning; }
	bool IsBlocked() const { return bIsBlocked; }
	void SetBlocked(const bool bInBlocked) { bIsBlocked = bInBlocked; }
	bool ShouldMoveAfterTurn() const { return bMoveAfterTurn; }
	void SetMoveAfterTurn(const bool bInMoveAfterTurn) { bMoveAfterTurn = bInMoveAfterTurn; }

	float GetTurnSpeed() const { return TurnSpeed; }
	void SetTurnSpeed(const float InTurnSpeed) { TurnSpeed = InTurnSpeed; }
	float GetTurnTime() const { return TurnTime; }
	void SetTurnTime(const float InTurnTime) { TurnTime = InTurnTime; }
	float GetCounterTurnTime() const { return CounterTurnTime; }
	void SetCounterTurnTime(const float InCounterTurnTime) { CounterTurnTime = InCounterTurnTime; }

	bool IsWheeled() const { return bWheeled; }
	void SetWheeled(const bool bInWheeled) { bWheeled = bInWheeled; }
	float GetTurnRadius() const { return TurnRadius; }
	void SetTurnRadius(const float InTurnRadius) { TurnRadius = InTurnRadius; }
	float GetCornerAssist() const { return CornerAssist; }
	void SetCornerAssist(const float InCornerAssist) { CornerAssist = InCornerAssist; }

	/** The next position after InDelta seconds of straight driving. */
	Vec2f GetStepFrom(const Vec2f& InPosition, float InDelta) const;

	TurnState& GetTurn() { return Turn; }
	ArcTurn& GetArc() { return Arc; }

private:
	bool bIsRunning{ false };
	bool bMoveAfterTurn{ false };
	bool bIsBlocked{ false };
	float MoveSpeed{ 100.0f };
	float CornerAssist{ 0.0f };
	float TurnTime{ 0.0f };
	float CounterTurnTime{ 0.0f };
	float TurnSpeed{ 1.0f };
	TurnState Turn;
	bool bWheeled{ false };
	float TurnRadius{ 0.0f };
	ArcTurn Arc;
	Vec2f Direction{ Vec2f(0.0f, 1.0f) };
};
} // namespace game::model
