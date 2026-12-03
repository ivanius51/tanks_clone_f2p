#pragma once

#include "game/objects/GameObject.h"
#include "model/physics/PhysicsObject.h"
#include "model/physics/PhysicsTypes.h"
#include "templates/TRefCountedHandle.h"
#include "model/base/MathTypes.h"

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
	virtual bool SweepHit(const model::Vec2f& InFrom, const model::Vec2f& InTo, const model::Vec2f& InHalf, float& OutFraction) const;

protected:
	void OnDestroying() override;
	void Reinit() override;
	model::BodyId GetBodyId() const;
	PhysicsObject* FindBlocker(const model::RectF& InRect) const;
	PhysicsObject* FindBlocker(const model::RectF& InRect, const model::RectF& InCurrent) const;
	bool IsInsideBounds(const model::RectF& InRect) const;

	model::CollisionChannel GetCollisionChannel() const;

private:
	bool EnsureBody() const;

	mutable model::PhysicsObject Physics;
	model::RectF Bounds;
};
} // namespace game
