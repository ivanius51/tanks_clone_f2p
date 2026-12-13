#pragma once

#include "core/ObjectEnums.h"
#include "model/base/MathTypes.h"
#include "model/physics/PhysicsTypes.h"

namespace game::model
{
/** Collision box rules and body bookkeeping of a physics object, without engine dependencies. */
class PhysicsObject
{
public:
	void SetBounds(const RectF& InBounds);
	const RectF& GetBounds() const;
	bool HasBounds() const;
	/** True when the rect lies fully inside the bounds, or when no bounds are set. */
	bool IsInsideBounds(const RectF& InRect) const;

	/** Collision box size in pixels; a zero component means the size comes from the sprite. */
	void SetConfiguredSize(const Vec2f& InSize);
	const Vec2f& GetConfiguredSize() const;

	/** Box centered at InCenter: the configured size when both components are positive (scale 1), else InSpriteSize times InScale. */
	RectF GetCollisionRectAt(const Vec2f& InCenter, const Vec2f& InSpriteSize, const Vec2f& InScale, float InRotation, EObjectType InType) const;

	/** Bullets are projectiles, passable objects are dynamic world objects, everything else blocks as a pawn. */
	static CollisionChannel GetCollisionChannel(EObjectType InType, bool bInPassable);

	BodyId GetBodyId() const;
	bool HasBody() const;
	/** True when a body exists and its size differs from the box (the body must be recreated). */
	bool NeedsBodyRebuild(const RectF& InBox) const;
	void SetBody(BodyId InBody, const Vec2f& InSize);
	void ResetBody();

private:
	BodyId Body;
	Vec2f BodySize;
	RectF Bounds;
	bool bHasBounds{ false };
	Vec2f ConfiguredSize;
};
} // namespace game::model
