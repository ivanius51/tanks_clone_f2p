#include "game/objects/PhysicsObject.h"

#include <algorithm>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "model/physics/Collision.h"
#include "model/base/MathTypes.h"

namespace game
{

namespace
{
	constexpr float OverlapEpsilon{ 0.01f };
}

bool PhysicsObject::Build()
{
	SetPassable(false);
	return true;
}

void PhysicsObject::Configure(const model::JsonValue::Object& InData)
{
	GameObjectState::Configure(InData);
	BodyRadiusShare = std::clamp(DataConverter::GetFloat(InData, "body_radius_share", BodyRadiusShare), 0.1f, 1.0f);
	Physics.SetConfiguredSize(model::Vec2f(DataConverter::GetFloat(InData, "collision_width_tiles", 0.0f), DataConverter::GetFloat(InData, "collision_height_tiles", 0.0f)) * TileSize);
}

void PhysicsObject::SetBounds(const model::RectF& InBounds)
{
	Bounds = InBounds;
	Physics.SetBounds(InBounds);
}

const model::RectF& PhysicsObject::GetBounds() const
{
	return Bounds;
}

bool PhysicsObject::HasBounds() const
{
	return Physics.HasBounds();
}

model::RectF PhysicsObject::GetCollisionRect() const
{
	return IsInWorld() ? GetCollisionRectAt(GetPosition()) : model::RectF();
}

model::RectF PhysicsObject::GetCollisionRectAt(const model::Vec2f& InPosition) const
{
	if (!IsInWorld())
	{
		return model::RectF();
	}
	const model::RectF Box{ Physics.GetCollisionRectAt(InPosition, GetVisualSize(), GetVisualScale(), GetRotation(), GetType()) };
	if (!UsesRoundBody())
	{
		return Box;
	}
	// The box shrinks with the circle: whatever asks the box must agree with what movement lets through.
	const model::Vec2f Size{ Box.Size * BodyRadiusShare };
	return model::RectF(InPosition.X - Size.X * 0.5f, InPosition.Y - Size.Y * 0.5f, Size.X, Size.Y);
}

bool PhysicsObject::IsCollidedTo(const GameObjectState* const InOther) const
{
	auto Other{ ObjectCast<PhysicsObject>(InOther) };
	if (!Other || !IsInWorld() || !Other->IsInWorld())
	{
		return false;
	}
	return GetCollisionRect().Intersects(Other->GetCollisionRect());
}

bool PhysicsObject::IsCollidedTo(const FGameObjectHandle& InOther) const
{
	return IsCollidedTo(InOther.Get());
}

bool PhysicsObject::Blocks(const model::RectF& InRect) const
{
	return InRect.Intersects(GetCollisionRect());
}

bool PhysicsObject::BlocksCircle(const model::Vec2f& InCenter, const float InRadius) const
{
	const model::RectF Box{ GetCollisionRect() };
	if (UsesRoundBody())
	{
		const float Reach{ InRadius + GetBodyRadius(Box) };
		const model::Vec2f Between{ InCenter - Box.GetCenter() };
		return Between.X * Between.X + Between.Y * Between.Y < Reach * Reach;
	}
	return model::collision::CircleIntersectsRect(InCenter, InRadius, Box);
}

float PhysicsObject::GetBodyRadius(const model::RectF& InBox) const
{
	return std::min(InBox.Size.X, InBox.Size.Y) * 0.5f;
}

PhysicsObject::~PhysicsObject()
{
	if (Physics.HasBody())
	{
		GameContext::Get<PhysicsManager>().Forget(Physics.GetBodyId());
		GameContext::Get<PhysicsManager>().GetWorld().DestroyBody(Physics.GetBodyId());
	}
}

void PhysicsObject::Reinit()
{
	if (Physics.HasBody())
	{
		GameContext::Get<PhysicsManager>().Forget(Physics.GetBodyId());
		GameContext::Get<PhysicsManager>().GetWorld().DestroyBody(Physics.GetBodyId());
		Physics.ResetBody();
	}
	GameObjectState::Reinit();
}

void PhysicsObject::OnDestroying()
{
	if (Physics.HasBody())
	{
		GameContext::Get<PhysicsManager>().GetWorld().SetEnabled(Physics.GetBodyId(), false);
	}
}

model::BodyId PhysicsObject::GetBodyId() const
{
	EnsureBody();
	return Physics.GetBodyId();
}

void PhysicsObject::SyncBody() const
{
	EnsureBody();
}

model::CollisionChannel PhysicsObject::GetCollisionChannel() const
{
	return model::PhysicsObject::GetCollisionChannel(GetType(), IsPassable());
}

bool PhysicsObject::EnsureBody() const
{
	if (!IsInWorld())
	{
		return false;
	}
	const model::RectF Box{ GetCollisionRect() };
	model::IPhysicsWorld& World{ GameContext::Get<PhysicsManager>().GetWorld() };
	if (Physics.NeedsBodyRebuild(Box))
	{
		GameContext::Get<PhysicsManager>().Forget(Physics.GetBodyId());
		World.DestroyBody(Physics.GetBodyId());
		Physics.ResetBody();
	}
	if (!Physics.HasBody())
	{
		model::BodyDef Definition;
		Definition.Type = model::BodyType::Kinematic;
		Definition.BodyShape.Kind = model::ShapeKind::Box;
		Definition.BodyShape.Anchor = model::Vec2f(0.0f, 0.0f);
		Definition.BodyShape.Size = Box.Size;
		Definition.Position = Box.Origin;
		const model::BodyId CreatedBody{ World.CreateBody(Definition) };
		Physics.SetBody(CreatedBody, Box.Size);
		GameContext::Get<PhysicsManager>().Bind(CreatedBody, const_cast<PhysicsObject*>(this));
	}
	World.SetPosition(Physics.GetBodyId(), Box.Origin);
	World.SetBodyFilter(Physics.GetBodyId(), GetCollisionChannel(), static_cast<unsigned>(GetTeam()) + 1);
	World.SetEnabled(Physics.GetBodyId(), !IsDestroying());
	return true;
}

bool PhysicsObject::SweepHit(const model::Vec2f& InFrom, const model::Vec2f& InTo, const model::Vec2f& InHalf, float& OutFraction) const
{
	if (!EnsureBody())
	{
		return false;
	}
	return GameContext::Get<PhysicsManager>().GetWorld().SweepBody(Physics.GetBodyId(), InFrom, InTo, InHalf, OutFraction);
}

bool PhysicsObject::IsAreaFree(const model::RectF& InRect) const
{
	return !FindBlocker(InRect);
}

PhysicsObject* PhysicsObject::FindBlocker(const model::RectF& InRect) const
{
	FPhysicsHandle Found = GameContext::Get<ObjectsFactory>().FindObjectIf<PhysicsObject>([this, &InRect](PhysicsObject& InObject)
		{
		if (&InObject == this || InObject.IsDestroying() || InObject.IsPassable())
		{
			return false;
		}
		auto Other{ ObjectCast<PhysicsObject>(&InObject) };
		return Other && Other->IsInWorld() && Other->Blocks(InRect); });
	return Found.Get();
}

PhysicsObject* PhysicsObject::FindBlocker(const model::RectF& InRect, const model::RectF& InCurrent) const
{
	FPhysicsHandle Found = GameContext::Get<ObjectsFactory>().FindObjectIf<PhysicsObject>([this, &InRect, &InCurrent](PhysicsObject& InObject)
		{
		if (&InObject == this || InObject.IsDestroying() || InObject.IsPassable())
		{
			return false;
		}
		auto Other{ ObjectCast<PhysicsObject>(&InObject) };
		if (!Other || !Other->IsInWorld() || !Other->Blocks(InRect))
		{
			return false;
		}
		if (!Other->Blocks(InCurrent))
		{
			return true;
		}
		const model::RectF Box{ Other->GetCollisionRect() };
		return model::collision::OverlapArea(InRect, Box) > model::collision::OverlapArea(InCurrent, Box) + OverlapEpsilon; });
	return Found.Get();
}

PhysicsObject* PhysicsObject::FindCircleBlocker(const model::Vec2f& InCenter, const float InRadius, const model::Vec2f& InCurrent) const
{
	const model::RectF Wanted(InCenter.X - InRadius, InCenter.Y - InRadius, InRadius * 2.0f, InRadius * 2.0f);
	const model::RectF Now(InCurrent.X - InRadius, InCurrent.Y - InRadius, InRadius * 2.0f, InRadius * 2.0f);
	FPhysicsHandle Found = GameContext::Get<ObjectsFactory>().FindObjectIf<PhysicsObject>([this, &InCenter, InRadius, &InCurrent, &Wanted, &Now](PhysicsObject& InObject)
		{
		if (&InObject == this || InObject.IsDestroying() || InObject.IsPassable())
		{
			return false;
		}
		auto Other{ ObjectCast<PhysicsObject>(&InObject) };
		if (!Other || !Other->IsInWorld() || !Other->BlocksCircle(InCenter, InRadius))
		{
			return false;
		}
		if (!Other->BlocksCircle(InCurrent, InRadius))
		{
			return true;
		}
		// Already touching it: a step is allowed only when it does not go deeper.
		const model::RectF Box{ Other->GetCollisionRect() };
		return model::collision::OverlapArea(Wanted, Box) > model::collision::OverlapArea(Now, Box) + OverlapEpsilon; });
	return Found.Get();
}

bool PhysicsObject::IsInsideBounds(const model::RectF& InRect) const
{
	return Physics.IsInsideBounds(InRect);
}


} // namespace game
