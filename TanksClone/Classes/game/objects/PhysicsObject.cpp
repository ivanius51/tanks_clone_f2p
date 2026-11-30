#include "game/objects/PhysicsObject.h"

#include <algorithm>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "model/Collision.h"
#include "ui/CocosConvert.h"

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

void PhysicsObject::SetBounds(const cocos2d::Rect& InBounds)
{
	Bounds = InBounds;
	Physics.SetBounds(view::cocos::FromCocos(InBounds));
}

const cocos2d::Rect& PhysicsObject::GetBounds() const
{
	return Bounds;
}

bool PhysicsObject::HasBounds() const
{
	return Physics.HasBounds();
}

cocos2d::Rect PhysicsObject::GetCollisionRect() const
{
	auto CurrentVisualNode = GetVisualNode();
	return CurrentVisualNode ? GetCollisionRectAt(CurrentVisualNode->getPosition()) : cocos2d::Rect();
}

cocos2d::Rect PhysicsObject::GetCollisionRectAt(const cocos2d::Vec2& InPosition) const
{
	auto CurrentVisualNode = GetVisualNode();
	if (!CurrentVisualNode)
	{
		return cocos2d::Rect();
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
	return view::cocos::ToCocos(Physics.GetCollisionRectAt(model::Vec2f(InPosition.x, InPosition.y), model::Vec2f(CurrentSize.width, CurrentSize.height), model::Vec2f(CurrentVisualNode->getScaleX(), CurrentVisualNode->getScaleY()), CurrentVisualNode->getRotation(), GetType()));
}

bool PhysicsObject::IsCollidedTo(const GameObject* const InOther) const
{
	auto Other = ObjectCast<PhysicsObject>(InOther);
	if (!Other || !GetVisual() || !Other->GetVisual())
	{
		return false;
	}
	return GetCollisionRect().intersectsRect(Other->GetCollisionRect());
}

bool PhysicsObject::IsCollidedTo(const FGameObjectHandle& InOther) const
{
	return IsCollidedTo(InOther.Get());
}

bool PhysicsObject::Blocks(const cocos2d::Rect& InRect) const
{
	return InRect.intersectsRect(GetCollisionRect());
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
	const model::RectF Box = view::cocos::FromCocos(GetCollisionRect());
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

bool PhysicsObject::SweepHit(const cocos2d::Vec2& InFrom, const cocos2d::Vec2& InTo, const cocos2d::Vec2& InHalf, float& OutFraction) const
{
	if (!EnsureBody())
	{
		return false;
	}
	return GameContext::Get<PhysicsManager>().GetWorld().SweepBody(Physics.GetBodyId(), model::Vec2f(InFrom.x, InFrom.y), model::Vec2f(InTo.x, InTo.y),
		model::Vec2f(InHalf.x, InHalf.y), OutFraction);
}

PhysicsObject* PhysicsObject::FindBlocker(const cocos2d::Rect& InRect) const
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
		const cocos2d::Rect Box = Other->GetCollisionRect();
		return model::collision::OverlapArea(view::cocos::FromCocos(InRect), view::cocos::FromCocos(Box)) > model::collision::OverlapArea(view::cocos::FromCocos(InCurrent), view::cocos::FromCocos(Box)) + OverlapEpsilon; });
	return Found.Get();
}

bool PhysicsObject::IsInsideBounds(const cocos2d::Rect& InRect) const
{
	return Physics.IsInsideBounds(view::cocos::FromCocos(InRect));
}

} // namespace game
