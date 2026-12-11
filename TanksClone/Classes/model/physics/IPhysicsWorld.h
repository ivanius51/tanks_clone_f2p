#pragma once

#include "model/physics/CellGrid.h"
#include "model/physics/PhysicsEvents.h"
#include "model/physics/PhysicsTypes.h"
#include "templates/TContainers.h"
#include "templates/TFunctionRef.h"

namespace game::model
{
/**
 * The seam between the game and a physics backend (the built-in simulation, a prebuilt library, a worker thread).
 * The game speaks only of bodies, shapes, collision profiles, sweeps and contacts, named after Unreal's physics
 * so another backend maps onto them. Step advances the world by a fixed time and only writes events; the caller
 * reads them with DrainEvents after Step returned, never during it, so a backend may step on its own thread.
 */
class IPhysicsWorld
{
public:
	virtual ~IPhysicsWorld() = default;

	virtual BodyId CreateBody(const BodyDef& InDefinition) = 0;
	virtual void DestroyBody(BodyId InBody) = 0;
	virtual Vec2f GetPosition(BodyId InBody) const = 0;
	virtual void SetPosition(BodyId InBody, const Vec2f& InPosition) = 0;
	virtual void SetVelocity(BodyId InBody, const Vec2f& InVelocity) = 0;

	/** What the body is for the others (its channel) and which group it belongs to; a disabled body blocks nothing. */
	virtual void SetBodyFilter(BodyId InBody, CollisionChannel InObjectType, unsigned InGroup) = 0;
	virtual void SetEnabled(BodyId InBody, bool bInEnabled) = 0;

	/** Moves one dynamic body by its velocity, stopping at the first blocking hit and queueing a ContactEvent. */
	virtual void StepBody(BodyId InBody, float InDeltaSeconds) = 0;

	/** Moves a shape from one center to another and reports the first body that blocks it. */
	virtual bool SweepSingle(const Vec2f& InStart, const Vec2f& InEnd, const Shape& InShape, const CollisionProfile& InProfile, HitResult& OutHit) const = 0;

	/** Sweeps a box against every body the filter accepts and reports the nearest hit; the filter lets the game apply its own rules (teams, owners). */
	virtual bool SweepFiltered(const Vec2f& InStart, const Vec2f& InEnd, const Vec2f& InHalf, TFunctionRef<bool(BodyId)> InAccept, HitResult& OutHit) const = 0;

	/** Every accepted body a swept box touches on its way, in body order (a shell meeting several shells). */
	virtual void SweepAll(const Vec2f& InStart, const Vec2f& InEnd, const Vec2f& InHalf, TFunctionRef<bool(BodyId)> InAccept, TArray<BodyId>& OutBodies) const = 0;

	/** Every accepted body whose center lies within a radius of a point (a blast). */
	virtual void QueryRadius(const Vec2f& InCenter, float InRadius, TFunctionRef<bool(BodyId)> InAccept, TArray<BodyId>& OutBodies) const = 0;

	/** The cells of a grid body, or null when the body is not a grid. */
	virtual const CellGrid* GetGrid(BodyId InBody) const = 0;

	/** Whether a box touches a standing part of a body. */
	virtual bool TestOverlap(BodyId InBody, const RectF& InArea) const = 0;

	/** Whether a circle touches a standing part of a body. */
	virtual bool TestOverlapCircle(BodyId InBody, const Vec2f& InCenter, float InRadius) const = 0;

	/** Sweeps a box with the given half size against one body; true with the entry fraction (0-1) on a hit. */
	virtual bool SweepBody(BodyId InBody, const Vec2f& InStart, const Vec2f& InEnd, const Vec2f& InHalf, float& OutTime) const = 0;

	/** Removes cells from a grid body where an impact came from, and queues a CarveEvent. */
	virtual GridCarveResult Carve(BodyId InBody, const RectF& InArea, HitSide InSide, float InDepthQuarters, int InDamage) = 0;

	/** Queues a contact the game found itself (a shell reaching a target), to be delivered with the other events. */
	virtual void ReportContact(const ContactEvent& InEvent) = 0;

	virtual void Step(float InDeltaSeconds) = 0;
	virtual void DrainEvents(IPhysicsEventSink& InSink) = 0;
};
} // namespace game::model
