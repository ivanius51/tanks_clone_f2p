#include "view/cocos/CocosObjectVisual.h"
#include "view/cocos/HeadlessVisuals.h"

#include <algorithm>
#include <string>

#include "core/ObjectCast.h"
#include "view/cocos/fx/Effects.h"
#include "ui/CocosConvert.h"
#include "view/cocos/VehicleView.h"

#include "cocos2d.h"

namespace game::view::cocos
{
namespace
{
	constexpr const char* UpdateScheduleKey = "GAME_OBJECT_UPDATE";
}

CocosObjectVisual::~CocosObjectVisual()
{
	Release();
}

void CocosObjectVisual::Attach(cocos2d::Node* const InNode)
{
	if (Node == InNode)
	{
		return;
	}

	Release();
	if (!InNode)
	{
		return;
	}

	Node = InNode;
	bPlainNode = dynamic_cast<cocos2d::Sprite*>(InNode) == nullptr;
	Node->retain();
	Node->setOnExitCallback([this]()
		{
			if (OnDetached)
			{
				OnDetached();
			} });
}

cocos2d::Node* CocosObjectVisual::GetNode() const
{
	return Node;
}

void CocosObjectVisual::SetPosition(const model::Vec2f& InPosition)
{
	if (Node)
	{
		Node->setPosition(InPosition.X, InPosition.Y);
	}
}

model::Vec2f CocosObjectVisual::GetPosition() const
{
	if (!Node)
	{
		return {};
	}
	const cocos2d::Vec2 Position = Node->getPosition();
	return { Position.x, Position.y };
}

void CocosObjectVisual::SetRotation(const float InRotation)
{
	if (Node)
	{
		Node->setRotation(InRotation);
	}
}

float CocosObjectVisual::GetRotation() const
{
	return Node ? Node->getRotation() : 0.0f;
}

void CocosObjectVisual::SetVisible(const bool bInVisible)
{
	bWantedVisible = bInVisible;
	if (Node)
	{
		Node->setVisible(bInVisible && !bCulled);
	}
}

void CocosObjectVisual::ScheduleRepeating(const std::string_view InKey, const float InInterval, const TFunction<void()>& InAction)
{
	if (Node)
	{
		Node->schedule([InAction](float)
			{ InAction(); }, InInterval, std::string(InKey));
	}
}

void CocosObjectVisual::SetCulled(const bool bInCulled)
{
	if (bCulled == bInCulled)
	{
		return;
	}
	bCulled = bInCulled;
	if (Node)
	{
		// Leaving the view remembers what the node showed; coming back restores it (others may have toggled it meanwhile).
		bWantedVisible = bInCulled ? Node->isVisible() : bWantedVisible;
		Node->setVisible(bWantedVisible && !bCulled);
	}
}

model::Vec2f CocosObjectVisual::GetSize() const
{
	if (!Node)
	{
		return model::Vec2f();
	}
	cocos2d::Size Size = Node->getContentSize();
	if (const auto* const Sprite = dynamic_cast<cocos2d::Sprite*>(Node))
	{
		if (const auto* const Frame = Sprite->getSpriteFrame())
		{
			Size = Frame->getRect().size;
		}
	}
	return model::Vec2f(Size.width, Size.height);
}

model::Vec2f CocosObjectVisual::GetScale() const
{
	return Node ? model::Vec2f(Node->getScaleX(), Node->getScaleY()) : model::Vec2f();
}

model::Vec2f CocosObjectVisual::GetScreenPoint(const model::Vec2f& InPoint) const
{
	if (auto* const Hull = dynamic_cast<cocos2d::Sprite*>(Node))
	{
		return FromCocos(Vehicle.TiltMuzzle(*Hull, ToCocos(InPoint)));
	}
	return InPoint;
}

void CocosObjectVisual::SetScale(const float InScale)
{
	if (Node)
	{
		Node->setScale(InScale);
	}
}

void CocosObjectVisual::SetScaleXY(const model::Vec2f& InScale)
{
	if (Node)
	{
		Node->setScale(InScale.X, InScale.Y);
	}
}

void CocosObjectVisual::SetAnimationSpeed(const std::string_view InLayer, const float InSpeed)
{
	cocos2d::Node* const Target = (Node && !InLayer.empty()) ? Node->getChildByName(std::string(InLayer)) : Node;
	if (!Target)
	{
		return;
	}
	if (auto* const Animation = CheckedCast<cocos2d::Speed>(Target->getActionByTag(ToTag(EActionTag::Animation))))
	{
		Animation->setSpeed(InSpeed);
	}
}

void CocosObjectVisual::SetOpacity(const float InOpacity)
{
	if (!Node)
	{
		return;
	}
	const auto EnableCascade = [](cocos2d::Node& InNode, const auto& InSelf) -> void
	{
		InNode.setCascadeOpacityEnabled(true);
		for (cocos2d::Node* const Child : InNode.getChildren())
		{
			InSelf(*Child, InSelf);
		}
	};
	EnableCascade(*Node, EnableCascade);
	Node->setOpacity(static_cast<GLubyte>(std::clamp(InOpacity, 0.0f, 1.0f) * 255.0f));
}

bool CocosObjectVisual::HasParent() const
{
	return Node && Node->getParent();
}

void CocosObjectVisual::PlayEffect(const std::string_view InEffectId, const model::Vec2f& InPosition, const model::Vec2f& InShotDirection, const model::EffectStyle& InStyle)
{
	if (Node && !bPlainNode)
	{
		view::cocos::effects::Play(InEffectId, Node->getParent(), ToCocos(InPosition), ToCocos(InShotDirection), InStyle);
	}
}

void CocosObjectVisual::PlayExplosion(const model::Vec2f& InPosition, const bool bInBig)
{
	if (Node && !bPlainNode)
	{
		view::cocos::effects::Explosion(Node->getParent(), ToCocos(InPosition), bInBig);
	}
}

void CocosObjectVisual::ApplyAttachment(const model::Attachment& InAttachment, const model::AttachmentSet::EChange InChange)
{
	if (bPlainNode)
	{
		return;
	}
	VehicleView& View = Vehicle;
	if (InAttachment.Kind == "shield")
	{
		if (InChange == model::AttachmentSet::EChange::Pulse)
		{
			View.PlayShieldHit(Node);
		}
		else
		{
			View.SetShield(Node, InAttachment.bActive);
		}
	}
	else if (InAttachment.Kind == "shadow")
	{
		if (InAttachment.bActive && Node)
		{
			if (InChange == model::AttachmentSet::EChange::Pulse)
			{
				View.UpdateBodyShadow(Node, Node->getPosition());
			}
		}
		else
		{
			View.RemoveBodyShadow();
		}
	}
	else if (InAttachment.Kind == "tilt")
	{
		if (InChange == model::AttachmentSet::EChange::Pulse)
		{
			if (auto* const Hull = dynamic_cast<cocos2d::Sprite*>(Node))
			{
				View.UpdateTilt(*Hull);
			}
		}
	}
	else if (InAttachment.Kind == "light")
	{
		if (InAttachment.bActive && InChange == model::AttachmentSet::EChange::Pulse && Node)
		{
			if (auto* const Hull = dynamic_cast<cocos2d::Sprite*>(Node))
			{
				View.UpdateLight(*Hull);
			}
		}
	}
	else if (InAttachment.Kind == "turret")
	{
		View.ShowWeaponTurret(Node, InAttachment.Param, InAttachment.Variant);
	}
}

void CocosObjectVisual::PlayRecoil(const model::Vec2f& InShotDirection)
{
	Vehicle.Kick(InShotDirection);
}

void CocosObjectVisual::PlayRepairPulse(const model::Vec2f& InPosition)
{
	if (Node && !bPlainNode)
	{
		view::cocos::effects::RepairPulse(Node->getParent(), ToCocos(InPosition));
	}
}

bool CocosObjectVisual::IsRunning() const
{
	return Node && Node->isRunning();
}

void CocosObjectVisual::RemoveFromParentLater()
{
	if (!Node)
	{
		return;
	}

	cocos2d::Node* const CurrentNode = Node;
	CurrentNode->retain();
	CurrentNode->setVisible(false);
	cocos2d::Director::getInstance()->getScheduler()->performFunctionInCocosThread([CurrentNode]()
		{
			CurrentNode->removeFromParent();
			CurrentNode->release(); });
}

void CocosObjectVisual::ScheduleUpdate(const TFunction<void(float)>& InUpdate)
{
}

void CocosObjectVisual::UnscheduleUpdate()
{
}

void CocosObjectVisual::SetOnDetached(const TFunction<void()>& InOnDetached)
{
	OnDetached = InOnDetached;
}

void CocosObjectVisual::Release()
{
	UnscheduleUpdate();
	if (!Node)
	{
		OnDetached = nullptr;
		return;
	}

	Node->setOnExitCallback(nullptr);
	Node->release();
	Node = nullptr;
	OnDetached = nullptr;
}
} // namespace game::view::cocos
