#pragma once

#include "game/objects/PhysicsObject.h"
#include "model/combat/ArcTurn.h"
#include "model/combat/TurnState.h"
#include "templates/TRefCountedHandle.h"

namespace game
{
class MovableObject;
using FMovableHandle = THandle<MovableObject>;

class MovableObject : public PhysicsObject
{
public:
	bool Build() override;
	void Configure(const model::JsonValue::Object& InData) override;

	void Move();
	void Run();
	void Stop();
	/** Everything a movement command can change: a command that leaves it equal did nothing. */
	std::uint64_t GetControlStateKey() const;
	bool TurnOn(float InAngle);
	bool TurnTo(float InAngle);
	bool IsTurning() const;
	float GetTurnSpeed() const;
	void SetTurnSpeed(float InSpeed);

	const model::Vec2f& GetDirection() const;
	float GetSpeed() const;
	float GetTurnTime() const;
	void SetSpeed(float InSpeed);
	bool IsRunning() const;
	bool IsWheeled() const { return bWheeled; }
	bool IsBlocked() const;

	void OnCommandReceived(const GameCommand& InCommand) override;

	bool CanMoveTo(const model::Vec2f& InPosition) const;

protected:
	virtual bool IsBlockedByGround(const model::Vec2f& InPosition) const;
	virtual void OnMoveStart();
	virtual void OnMoveEnd();
	virtual void OnBlocked();
	/** Shoves what stands in the way of this step; true when both moved. */
	virtual bool PushAhead([[maybe_unused]] float InStep) { return false; }
	virtual void OnTurnFinished();
	void UpdateDirection(float InAngle);
	void Update(float InDelta) override;

	void MoveTowards(float InAngle);

private:
	float GetFacing() const;
	float GetCounterTurnTime() const;
	void StartArc(float InAngle);
	void UpdateArc(float InDelta);
	void FinishArc();
	void BeginTurn();
	void UpdateTurn(float InDelta);
	void FinishTurn();
	bool SlideAroundCorner(float InStep);
	void SeparateFromOthers(float InDelta);
	void SetAnimationSpeed(float InSpeed);
	void SetTrackSpeeds(float InLeft, float InRight);

	bool bIsRunning{ false };
	bool bMoveAfterTurn{ false };
	bool bIsBlocked{ false };
	float MoveSpeed{ 100.0f };
	float CornerAssist{ 0.0f };
	float TurnTime{ 0.0f };
	float CounterTurnTime{ 0.0f };
	float TurnAnimationSpeed{ 0.0f };
	float TurnSpeed{ 1.0f };
	float TrackReferenceSpeed{ 100.0f };
	model::TurnState Turn;
	bool bWheeled{ false };
	float TurnRadius{ 0.0f };
	model::ArcTurn Arc;

	model::Vec2f Direction{ model::Vec2f(0.0f, 1.0f) };
};
} // namespace game
