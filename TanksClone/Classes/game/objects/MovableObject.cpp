#include "game/objects/MovableObject.h"
#include "model/replay/Replay.h"

#include <algorithm>
#include <cmath>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/control/GameCommand.h"
#include "model/physics/Collision.h"
#include "model/physics/CornerSlide.h"
#include "model/combat/TurnState.h"

namespace game
{

namespace
{
	constexpr float UpDegrees{ 0.0f };
	constexpr float DownDegrees{ 180.0f };
	constexpr float LeftDegrees{ 270.0f };
	constexpr float RightDegrees{ 90.0f };

	constexpr float DegreesToRadians{ 3.14159265358979323846f / 180.0f };

	// A move is split into steps of at most this many pixels, so that a long frame
	// cannot carry the tank through (or into) a wall.
	constexpr float MaxStep{ 8.0f };

	constexpr float SeparationEpsilon{ 0.01f };
	// How far a blocked tank looks sideways for a way around a corner, by default, and in what steps.
	constexpr float DefaultCornerAssist{ TileSize / 3.0f };
	constexpr float CornerProbeStep{ 1.0f };

	constexpr float DefaultTurnTime{ 0.12f };
	constexpr float DefaultCounterTurnTime{ 0.08f };
	constexpr float DefaultTurnEase{ 2.0f };
	constexpr float DefaultTurnAnimationSpeed{ 1.5f };
	constexpr float MoveAnimationSpeed{ 1.0f };
	// Two facings closer than this are the same facing.
	constexpr float SameFacingDegrees{ 1.0f };
	constexpr float MinTurnSpeed{ 0.05f };
	constexpr float DefaultTurnRadiusTiles{ 1.0f };
	constexpr float DefaultTrackReferenceSpeed{ 100.0f };
	const std::string LeftTrackName{ "track_left" };
	const std::string RightTrackName{ "track_right" };

	bool IsSameFacing(const float InFirst, const float InSecond)
	{
		return std::fabs(model::TurnState::Difference(InFirst, InSecond)) < SameFacingDegrees;
	}
}

bool MovableObject::Build()
{
	const bool bResult{ PhysicsObject::Build() };
	SetMovable(true);
	StartUpdating();
	return bResult;
}

void MovableObject::Configure(const model::JsonValue::Object& InData)
{
	PhysicsObject::Configure(InData);
	MoveSpeed = DataConverter::GetFloat(InData, "speed", MoveSpeed);
	CornerAssist = DataConverter::GetFloat(InData, "corner_assist", DefaultCornerAssist);
	TurnTime = DataConverter::GetFloat(InData, "turn_time", DefaultTurnTime);
	CounterTurnTime = DataConverter::GetFloat(InData, "counter_turn_time", DefaultCounterTurnTime);
	TurnAnimationSpeed = DataConverter::GetFloat(InData, "turn_anim_speed", DefaultTurnAnimationSpeed);
	Turn.SetEaseRate(DataConverter::GetFloat(InData, "turn_ease", DefaultTurnEase));
	bWheeled = DataConverter::GetString(InData, "movement", "tracks") == "wheels";
	TurnRadius = DataConverter::GetFloat(InData, "turn_radius_tiles", DefaultTurnRadiusTiles) * TileSize;
	TrackReferenceSpeed = std::max(1.0f, DataConverter::GetFloat(InData, "track_reference_speed", DefaultTrackReferenceSpeed));
}

const model::Vec2f& MovableObject::GetDirection() const
{
	return Direction;
}

float MovableObject::GetSpeed() const
{
	return MoveSpeed;
}

void MovableObject::SetSpeed(const float InSpeed)
{
	MoveSpeed = InSpeed;
}

bool MovableObject::IsRunning() const
{
	return bIsRunning;
}

bool MovableObject::IsBlocked() const
{
	return bIsBlocked;
}

bool MovableObject::IsTurning() const
{
	return Turn.IsTurning() || Arc.IsTurning();
}

float MovableObject::GetTurnSpeed() const
{
	return TurnSpeed;
}

void MovableObject::SetTurnSpeed(const float InSpeed)
{
	TurnSpeed = std::max(InSpeed, MinTurnSpeed);
}

float MovableObject::GetTurnTime() const
{
	return TurnTime / TurnSpeed;
}

float MovableObject::GetCounterTurnTime() const
{
	return CounterTurnTime / TurnSpeed;
}

void MovableObject::OnTurnFinished()
{
}

void MovableObject::OnMoveStart()
{
	bIsRunning = true;
}

void MovableObject::OnMoveEnd()
{
	bIsRunning = false;
}

void MovableObject::OnBlocked()
{
	SetAnimationSpeed(0.0f);
}

void MovableObject::UpdateDirection(const float InAngle)
{
	// angle:   0  90  180  270  360
	// sin (x): 0   1    0   -1    0
	// cos (y): 1   0   -1    0    1
	const float Radians{ InAngle * DegreesToRadians };
	Direction.X = std::sin(Radians);
	Direction.Y = std::cos(Radians);
}

bool MovableObject::CanMoveTo(const model::Vec2f& InPosition) const
{
	const model::RectF CurrentRect{ GetCollisionRectAt(InPosition) };
	if (UsesRoundBody())
	{
		// The circle inside the box: its corners do not catch on a wall edge, and it fits a gap its width fits.
		const float Radius{ std::min(CurrentRect.Size.X, CurrentRect.Size.Y) * 0.5f };
		return IsInsideBounds(CurrentRect) && !FindCircleBlocker(InPosition, Radius, GetPosition()) && !IsBlockedByGround(InPosition);
	}
	return IsInsideBounds(CurrentRect) && !FindBlocker(CurrentRect, GetCollisionRect()) && !IsBlockedByGround(InPosition);
}

bool MovableObject::IsBlockedByGround(const model::Vec2f&) const
{
	return false;
}

bool MovableObject::SlideAroundCorner(const float InStep)
{
	// The rule itself lives in the model; here only "does the body fit there" is answered.
	model::Vec2f Slide;
	if (!model::collision::FindCornerSlide(GetPosition(), Direction, InStep, CornerAssist, CornerProbeStep, [this](const model::Vec2f& InPosition)
			{ return CanMoveTo(InPosition); }, Slide))
	{
		return false;
	}
	SetPosition(Slide);
	return true;
}

void MovableObject::SeparateFromOthers(const float InDelta)
{
	if (!IsInWorld())
	{
		return;
	}

	const auto Self{ GetCollisionRect() };
	// Round bodies must separate by the same circle they move by, else a glide past one shoves it.
	const float Radius{ std::min(Self.Size.X, Self.Size.Y) * 0.5f };
	const MovableObject* Other{ nullptr };
	GameContext::Get<ObjectsFactory>().ForEachObject(GetType(), [this, &Self, Radius, &Other](const FGameObjectHandle& InObject)
		{
		const MovableObject* Movable{ ObjectCast<MovableObject>(InObject.Get()) };
		if (!Other && Movable && Movable != this && !Movable->IsDestroying() && !Movable->IsPassable()
			&& Movable->IsInWorld() && model::collision::OverlapArea(Self, Movable->GetCollisionRect()) > 0.0f
			&& (!UsesRoundBody() || Movable->BlocksCircle(GetPosition(), Radius)))
		{
			Other = Movable;
		} });
	if (!Other)
	{
		return;
	}

	// Out along the axis where the overlap is smallest, away from the other one's center.
	const auto Box{ Other->GetCollisionRect() };
	const float OverlapX{ std::min(Self.GetMaxX(), Box.GetMaxX()) - std::max(Self.GetMinX(), Box.GetMinX()) };
	const float OverlapY{ std::min(Self.GetMaxY(), Box.GetMaxY()) - std::max(Self.GetMinY(), Box.GetMinY()) };
	const model::Vec2f Away{ GetPosition() - Box.GetCenter() };
	// Exactly on top of each other: the two pick opposite sides.
	const float Tie{ this < Other ? -1.0f : 1.0f };
	const float SideX{ std::fabs(Away.X) > SeparationEpsilon ? (Away.X > 0.0f ? 1.0f : -1.0f) : Tie };
	const float SideY{ std::fabs(Away.Y) > SeparationEpsilon ? (Away.Y > 0.0f ? 1.0f : -1.0f) : Tie };
	model::Vec2f Push{ OverlapX < OverlapY ? model::Vec2f(SideX, 0.0f) : model::Vec2f(0.0f, SideY) };
	Push *= std::min(std::min(OverlapX, OverlapY), MoveSpeed * InDelta);

	const model::Vec2f CurrentTarget{ GetPosition() + Push };
	if (CanMoveTo(CurrentTarget))
	{
		SetPosition(model::Vec2f(CurrentTarget.X, CurrentTarget.Y));
	}
}

void MovableObject::Update(const float InDelta)
{
	SeparateFromOthers(InDelta);

	if (!IsInWorld())
	{
		return;
	}
	if (Turn.IsTurning())
	{
		UpdateTurn(InDelta);
		return;
	}
	if (Arc.IsTurning())
	{
		UpdateArc(InDelta);
		return;
	}
	if (!bIsRunning)
	{
		return;
	}

	// Move in small steps; a step that hits a corner may slide sideways instead; stop when neither works.
	float CurrentRemaining{ InDelta * MoveSpeed };
	bool bBlocked{ false };
	while (CurrentRemaining > 0.0f && !bBlocked)
	{
		const float CurrentStep{ std::min(CurrentRemaining, MaxStep) };
		const auto CurrentNext{ GetPosition() + Direction * CurrentStep };
		if (CanMoveTo(CurrentNext))
		{
			SetPosition(CurrentNext);
		}
		else if (!PushAhead(CurrentStep) && !SlideAroundCorner(CurrentStep))
		{
			bBlocked = true;
		}
		CurrentRemaining -= CurrentStep;
	}

	if (!bBlocked)
	{
		if (bIsBlocked)
		{
			bIsBlocked = false;
			SetAnimationSpeed(MoveAnimationSpeed);
		}
	}
	else
	{
		bIsBlocked = true;
		OnBlocked();
	}
}

void MovableObject::Move()
{
	if (!IsInWorld())
	{
		return;
	}

	if (!bIsRunning)
	{
		OnMoveStart();
	}
	bIsBlocked = false;
	SetAnimationSpeed(MoveAnimationSpeed);
}

void MovableObject::Run()
{
	bIsRunning = true;
}

void MovableObject::Stop()
{
	if (bIsRunning)
	{
		OnMoveEnd();
	}
	bMoveAfterTurn = false;
	bIsRunning = false;
	bIsBlocked = false;

	if (IsInWorld() && !Turn.IsTurning())
	{
		SetAnimationSpeed(0.0f);
	}
}

bool MovableObject::TurnOn(const float InAngle)
{
	const float Facing{ Turn.IsTurning() ? Turn.GetTarget() : (Arc.IsTurning() ? Arc.GetTarget() : GetFacing()) };
	return TurnTo(Facing + InAngle);
}

bool MovableObject::TurnTo(const float InAngle)
{
	if (!IsInWorld())
	{
		return false;
	}
	if (bWheeled && !Turn.IsTurning())
	{
		if (Arc.IsTurning() && IsSameFacing(InAngle, Arc.GetTarget()))
		{
			return true;
		}
		if (!Arc.IsTurning() && IsSameFacing(InAngle, GetFacing()))
		{
			return false;
		}
		StartArc(InAngle);
		return true;
	}
	if (Turn.IsTurning())
	{
		if (IsSameFacing(InAngle, Turn.GetTarget()))
		{
			return true;
		}
		if (IsSameFacing(InAngle, Turn.GetPrevious()))
		{
			Turn.Reverse(GetCounterTurnTime());
		}
		else
		{
			Turn.Start(Turn.GetAngle(), InAngle, GetTurnTime());
		}
	}
	else
	{
		if (IsSameFacing(InAngle, GetFacing()))
		{
			return false;
		}
		Turn.Start(GetFacing(), InAngle, GetTurnTime());
	}
	BeginTurn();
	return true;
}

float MovableObject::GetFacing() const
{
	return IsInWorld() ? model::TurnState::Normalize(GetRotation()) : 0.0f;
}

void MovableObject::StartArc(const float InAngle)
{
	const model::Vec2f Position{ GetPosition() };
	Arc.Start(model::Vec2f(Position.X, Position.Y), GetFacing(), InAngle, TurnRadius);
	UpdateDirection(Arc.GetTarget());
	bMoveAfterTurn = true;
	bIsBlocked = false;
	if (!bIsRunning)
	{
		OnMoveStart();
	}
	SetAnimationSpeed(MoveAnimationSpeed);
}

void MovableObject::UpdateArc(const float InDelta)
{
	float CurrentRemaining{ InDelta * MoveSpeed };
	while (CurrentRemaining > 0.0f && Arc.IsTurning())
	{
		const float CurrentStep{ std::min(CurrentRemaining, MaxStep) };
		const model::Vec2f Next{ Arc.PeekPosition(CurrentStep) };
		if (!CanMoveTo(model::Vec2f(Next.X, Next.Y)))
		{
			// No room for the arc: finish the turn on the spot, as slowly as the vehicle's turn time says.
			const float Angle{ Arc.GetAngle() };
			const float Target{ Arc.GetTarget() };
			const bool bKeepMoving{ bMoveAfterTurn };
			Arc.Cancel();
			SetRotation(Angle);
			Turn.Start(Angle, Target, GetTurnTime());
			bMoveAfterTurn = bKeepMoving;
			BeginTurn();
			return;
		}
		const bool bFinished{ Arc.Advance(CurrentStep) };
		SetPosition(Next);
		SetRotation(Arc.GetAngle());
		CurrentRemaining -= CurrentStep;
		if (bFinished)
		{
			FinishArc();
		}
	}
}

void MovableObject::FinishArc()
{
	SetRotation(Arc.GetTarget());
	UpdateDirection(Arc.GetTarget());
	const bool bKeepMoving{ bMoveAfterTurn };
	bMoveAfterTurn = false;
	if (bKeepMoving)
	{
		Move();
	}
	else
	{
		Stop();
	}
	OnTurnFinished();
}

void MovableObject::BeginTurn()
{
	const bool bKeepMoveAfterTurn{ bMoveAfterTurn };
	Stop();
	bMoveAfterTurn = bKeepMoveAfterTurn;
	UpdateDirection(Turn.GetTarget());
	SetAnimationSpeed(TurnAnimationSpeed);
	// Turning in place drives only the outer track: the left one for a clockwise turn.
	const bool bClockwise{ model::TurnState::Difference(Turn.GetAngle(), Turn.GetTarget()) > 0.0f };
	SetTrackSpeeds(bClockwise ? TurnAnimationSpeed : 0.0f, bClockwise ? 0.0f : TurnAnimationSpeed);
	if (!Turn.IsTurning())
	{
		FinishTurn();
	}
}

void MovableObject::UpdateTurn(const float InDelta)
{
	const bool bFinished{ Turn.Update(InDelta) };
	SetRotation(Turn.GetAngle());
	if (bFinished)
	{
		FinishTurn();
	}
}

void MovableObject::FinishTurn()
{
	SetRotation(Turn.GetAngle());
	SetAnimationSpeed(0.0f);
	if (bMoveAfterTurn)
	{
		bMoveAfterTurn = false;
		Move();
	}
	OnTurnFinished();
}

void MovableObject::SetAnimationSpeed(const float InSpeed)
{
	if (!IsInWorld())
	{
		return;
	}

	SetVisualAnimationSpeed("", InSpeed);
	SetTrackSpeeds(InSpeed, InSpeed);
}

void MovableObject::SetTrackSpeeds(const float InLeft, const float InRight)
{
	if (!IsInWorld())
	{
		return;
	}
	// Treads keep pace with the ground: a faster tank flips track frames faster.
	const float GroundScale{ MoveSpeed / TrackReferenceSpeed };
	SetVisualAnimationSpeed(LeftTrackName, InLeft * GroundScale);
	SetVisualAnimationSpeed(RightTrackName, InRight * GroundScale);
}

void MovableObject::MoveTowards(const float InAngle)
{
	if (TurnTo(InAngle) && Turn.IsTurning())
	{
		bMoveAfterTurn = true;
	}
	else if (!Turn.IsTurning())
	{
		Move();
	}
}

std::uint64_t MovableObject::GetControlStateKey() const
{
	model::StateHash Hash;
	Hash.Add(static_cast<std::uint64_t>(bIsRunning) | static_cast<std::uint64_t>(bMoveAfterTurn) << 1 | static_cast<std::uint64_t>(bIsBlocked) << 2
			 | static_cast<std::uint64_t>(Turn.IsTurning()) << 3 | static_cast<std::uint64_t>(Arc.IsTurning()) << 4);
	Hash.AddFloat(Turn.IsTurning() ? Turn.GetTarget() : 0.0f);
	Hash.AddFloat(Arc.IsTurning() ? Arc.GetTarget() : 0.0f);
	Hash.AddFloat(GetFacing());
	return Hash.Get();
}

void MovableObject::OnCommandReceived(const GameCommand& InCommand)
{
	switch (InCommand.GetType())
	{
	case ECommandType::MoveForward:
		MoveTowards(UpDegrees);
		break;
	case ECommandType::MoveBack:
		MoveTowards(DownDegrees);
		break;
	case ECommandType::MoveLeft:
		MoveTowards(LeftDegrees);
		break;
	case ECommandType::MoveRight:
		MoveTowards(RightDegrees);
		break;
	case ECommandType::Stop:
		Stop();
		break;
	default: // Undefined and Shoot are not handled by a movable object
		break;
	}
}

} // namespace game
