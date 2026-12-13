#include "model/physics/PhysicsObject.h"
#include "model/physics/Collision.h"

namespace game::model
{

void PhysicsObject::SetBounds(const RectF& InBounds)
{
	Bounds = InBounds;
	bHasBounds = true;
}

const RectF& PhysicsObject::GetBounds() const
{
	return Bounds;
}

bool PhysicsObject::HasBounds() const
{
	return bHasBounds;
}

bool PhysicsObject::IsInsideBounds(const RectF& InRect) const
{
	if (!bHasBounds)
	{
		return true;
	}
	return collision::IsInside(Bounds, InRect);
}

void PhysicsObject::SetConfiguredSize(const Vec2f& InSize)
{
	ConfiguredSize = InSize;
}

const Vec2f& PhysicsObject::GetConfiguredSize() const
{
	return ConfiguredSize;
}

RectF PhysicsObject::GetCollisionRectAt(const Vec2f& InCenter, const Vec2f& InSpriteSize, const Vec2f& InScale, float InRotation, EObjectType InType) const
{
	bool bVehicle{ InType == EObjectType::Vehicle };
	if (ConfiguredSize.X > 0.0f && ConfiguredSize.Y > 0.0f)
	{
		return collision::MakeBodyRect(InCenter, ConfiguredSize, Vec2f(1.0f, 1.0f), InRotation, bVehicle);
	}
	return collision::MakeBodyRect(InCenter, InSpriteSize, InScale, InRotation, bVehicle);
}

CollisionChannel PhysicsObject::GetCollisionChannel(EObjectType InType, bool bInPassable)
{
	if (InType == EObjectType::Bullet)
	{
		return CollisionChannel::Projectile;
	}
	return bInPassable ? CollisionChannel::WorldDynamic : CollisionChannel::Pawn;
}

BodyId PhysicsObject::GetBodyId() const
{
	return Body;
}

bool PhysicsObject::HasBody() const
{
	return Body.IsValid();
}

bool PhysicsObject::NeedsBodyRebuild(const RectF& InBox) const
{
	return Body.IsValid() && (BodySize.X != InBox.Size.X || BodySize.Y != InBox.Size.Y);
}

void PhysicsObject::SetBody(BodyId InBody, const Vec2f& InSize)
{
	Body = InBody;
	BodySize = InSize;
}

void PhysicsObject::ResetBody()
{
	Body = BodyId{};
	BodySize = Vec2f{};
}

} // namespace game::model
