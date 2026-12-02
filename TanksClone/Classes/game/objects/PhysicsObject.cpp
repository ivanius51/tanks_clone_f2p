#include "game/objects/PhysicsObject.h"

#include <algorithm>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "model/Collision.h"
#include "ui/CocosConvert.h"
#include "model/MathTypes.h"

namespace game
{

namespace
{
	constexpr float OverlapEpsilon = 0.01f;
}

bool PhysicsObject::Build()
{
	SetPassable(false);
	return true;
}

void PhysicsObject::Configure(const model::JsonValue::Object& InData)
{
	GameObject::Configure(InData);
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
	auto CurrentVisualNode = GetVisualNode();
	return CurrentVisualNode ? GetCollisionRectAt(view::cocos::FromCocos(CurrentVisualNode->getPosition())) : model::RectF();
}

model::RectF PhysicsObject::GetCollisionRectAt(const model::Vec2f& InPosition) const
{
	auto CurrentVisualNode = GetVisualNode();
	if (!CurrentVisualNode)
	{
		return model::RectF();
	}

	// Size of the visible sprite pixels.
	cocos2d::Size CurrentSize = CurrentVisualNode->getContentSize();
	if (auto CurrentSprite = CheckedCast<cocos2d::Sprite>(CurrentVisualNode))
	{
		if (auto CurrentFrame = CurrentSprite->getSpriteFrame())
		{
			CurrentSize = CurrentFrame->getRect().size;
		}
	}
	return Physics.GetCollisionRectAt(InPosition, model::Vec2f(CurrentSize.width, CurrentSize.height), model::Vec2f(CurrentVisualNode->getScaleX(), CurrentVisualNode->getScaleY()), CurrentVisualNode->getRotation(), GetType());
}

bool PhysicsObject::IsCollidedTo(const GameObject* const InOther) const
{
	auto Other = ObjectCast<PhysicsObject>(InOther);
	if (!Other || !GetVisual() || !Other->GetVisual())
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

PhysicsObject::~PhysicsObject()
{
	if (Physics.HasBody())
	{
		GameContext::Get<PhysicsManager>().Forget(Physics.GetBodyId());
		GameContext::Get<PhysicsManager>().GetWorld().DestroyBody(Physics.GetBodyId());
	}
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
	if (!GetVisual())
	{
		return false;
	}
	const model::RectF Box = GetCollisionRect();
	model::IPhysicsWorld& World = GameContext::Get<PhysicsManager>().GetWorld();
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
		const model::BodyId CreatedBody = World.CreateBody(Definition);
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

PhysicsObject* PhysicsObject::FindBlocker(const model::RectF& InRect) const
{
	FPhysicsHandle Found = GameContext::Get<ObjectsFactory>().FindObjectIf<PhysicsObject>([this, &InRect](PhysicsObject& InObject)
		{
		if (&InObject == this || InObject.IsDestroying() || InObject.IsPassable())
		{
			return false;
		}
		auto Other = ObjectCast<PhysicsObject>(&InObject);
		return Other && Other->GetVisual() && Other->Blocks(InRect); });
	return Found.Get();
}

PhysicsObject* PhysicsObject::FindBlocker(const cocos2d::Rect& InRect, const cocos2d::Rect& InCurrent) const
{
	return FindBlocker(view::cocos::FromCocos(InRect), view::cocos::FromCocos(InCurrent));
}

PhysicsObject* PhysicsObject::FindBlocker(const model::RectF& InRect, const model::RectF& InCurrent) const
{
	FPhysicsHandle Found = GameContext::Get<ObjectsFactory>().FindObjectIf<PhysicsObject>([this, &InRect, &InCurrent](PhysicsObject& InObject)
		{
		if (&InObject == this || InObject.IsDestroying() || InObject.IsPassable())
		{
			return false;
		}
		auto Other = ObjectCast<PhysicsObject>(&InObject);
		if (!Other || !Other->GetVisual() || !Other->Blocks(InRect))
		{
			return false;
		}
		if (!Other->Blocks(InCurrent))
		{
			return true;
		}
		const model::RectF Box = Other->GetCollisionRect();
		return model::collision::OverlapArea(InRect, Box) > model::collision::OverlapArea(InCurrent, Box) + OverlapEpsilon; });
	return Found.Get();
}

bool PhysicsObject::IsInsideBounds(const cocos2d::Rect& InRect) const
{
	return IsInsideBounds(view::cocos::FromCocos(InRect));
}

bool PhysicsObject::IsInsideBounds(const model::RectF& InRect) const
{
	return Physics.IsInsideBounds(InRect);
}


} // namespace game
