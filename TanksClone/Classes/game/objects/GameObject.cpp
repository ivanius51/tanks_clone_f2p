#include "game/objects/GameObject.h"

#include <utility>

#include "cocos2d.h"

namespace game
{
GameObject::GameObject() = default;

GameObject::~GameObject()
{
	SetVisual(nullptr);
}

cocos2d::Node* GameObject::GetEffectsParent() const
{
	cocos2d::Node* const Node = GetVisualNode();
	return Node ? Node->getParent() : nullptr;
}

cocos2d::Node* GameObject::GetVisualNode() const
{
	return Visual.GetNode();
}

void GameObject::SetOnDestroyCallback(const TFunction<void(GameObject*)>& InOnDestroyCallback)
{
	OnDestroyCallback = InOnDestroyCallback;
}

void GameObject::SetOnKilledCallback(const TFunction<void(GameObject&)>& InOnKilledCallback)
{
	OnKilledCallback = InOnKilledCallback;
}

void GameObject::SetVisualNode(cocos2d::Node* const InVisualNode)
{
	Visual.Attach(InVisualNode);
	if (InVisualNode)
	{
		const cocos2d::Vec2 NodePosition = InVisualNode->getPosition();
		GetModel().SetPosition(model::Vec2f(NodePosition.x, NodePosition.y));
		GetModel().SetRotation(InVisualNode->getRotation());
	}
	SetVisual(InVisualNode ? &Visual : nullptr);
}

model::Vec2f GameObject::GetPosition() const
{
	const cocos2d::Node* const CurrentNode = Visual.GetNode();
	if (!CurrentNode)
	{
		return viewmodel::GameObjectState::GetPosition();
	}
	return model::Vec2f(CurrentNode->getPositionX(), CurrentNode->getPositionY());
}

float GameObject::GetRotation() const
{
	const cocos2d::Node* const CurrentNode = Visual.GetNode();
	return CurrentNode ? CurrentNode->getRotation() : viewmodel::GameObjectState::GetRotation();
}

cocos2d::Vec2 GameObject::GetPositionVec2() const
{
	const model::Vec2f Position = GetPosition();
	return cocos2d::Vec2(Position.X, Position.Y);
}

void GameObject::OnDestroy()
{
	viewmodel::GameObjectState::OnDestroy();

	auto CurrentCallback = std::move(OnDestroyCallback);
	OnDestroyCallback = nullptr;
	if (CurrentCallback)
	{
		CurrentCallback(this);
	}
}

void GameObject::NotifyKilled()
{
	if (OnKilledCallback)
	{
		OnKilledCallback(*this);
	}
}

void GameObject::OnVisualDetached()
{
	THandle<GameObject> SelfGuard(this);
	viewmodel::GameObjectState::OnVisualDetached();
	if (!IsDestroying())
	{
		Destroy();
	}
}

} // namespace game
