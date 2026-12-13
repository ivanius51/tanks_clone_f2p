#pragma once

#include "game/objects/GameObject.h"
#include "model/physics/PhysicsObject.h"
#include "model/physics/PhysicsTypes.h"
#include "templates/TRefCountedHandle.h"
#include "model/base/MathTypesFwd.h"

namespace game
{
class PhysicsObject;
using FPhysicsHandle = THandle<PhysicsObject>;

class PhysicsObject : public GameObjectState
{
public:
	~PhysicsObject() override;

	bool Build() override;
	void Configure(const model::JsonValue::Object& InData) override;

	void SetBounds(const model::RectF& InBounds);
	const model::RectF& GetBounds() const;
	bool HasBounds() const;

	model::RectF GetCollisionRect() const;
	model::RectF GetCollisionRectAt(const model::Vec2f& InPosition) const;

	virtual void SyncBody() const;

	bool IsCollidedTo(const GameObjectState* InOther) const;
	bool IsCollidedTo(const FGameObjectHandle& InOther) const;

	/** Nothing solid but this object overlaps the rect. */
	bool IsAreaFree(const model::RectF& InRect) const;

	virtual bool Blocks(const model::RectF& InRect) const;
	/** Whether a round body of this size at this center would touch it (what a tank fits through is judged by its circle). */
	virtual bool BlocksCircle(const model::Vec2f& InCenter, float InRadius) const;
	/** A body that collides as a circle (its box is the square around it); tanks do, so a corner does not catch them. */
	virtual bool UsesRoundBody() const { return false; }
	/** The radius of a round body whose box this is. "body_radius_share" trims such a box to the drawn hull. */
	float GetBodyRadius(const model::RectF& InBox) const;
	virtual bool SweepHit(const model::Vec2f& InFrom, const model::Vec2f& InTo, const model::Vec2f& InHalf, float& OutFraction) const;

protected:
	void OnDestroying() override;
	void Reinit() override;
	model::BodyId GetBodyId() const;
	PhysicsObject* FindBlocker(const model::RectF& InRect) const;
	PhysicsObject* FindBlocker(const model::RectF& InRect, const model::RectF& InCurrent) const;
	/** The circle version: blocked at InCenter and not already (or more) at InCurrent. */
	PhysicsObject* FindCircleBlocker(const model::Vec2f& InCenter, float InRadius, const model::Vec2f& InCurrent) const;
	bool IsInsideBounds(const model::RectF& InRect) const;

	model::CollisionChannel GetCollisionChannel() const;

private:
	bool EnsureBody() const;

	mutable model::PhysicsObject Physics;
	model::RectF Bounds;
	float BodyRadiusShare{ 0.9f };
};
} // namespace game
