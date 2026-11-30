#include "view/cocos/CocosObjectVisual.h"

#include <string>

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
	if (Node)
	{
		Node->setVisible(bInVisible);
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
	cocos2d::Director::getInstance()->getScheduler()->schedule(
		[this, InUpdate](const float InDelta)
		{
			if (IsRunning())
			{
				InUpdate(InDelta);
			}
		},
		this, 0.0f, CC_REPEAT_FOREVER, 0.0f, false, UpdateScheduleKey);
}

void CocosObjectVisual::UnscheduleUpdate()
{
	if (cocos2d::Director* const Director = cocos2d::Director::getInstance())
	{
		Director->getScheduler()->unschedule(UpdateScheduleKey, this);
	}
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
