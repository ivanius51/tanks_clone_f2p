#include "game/objects/GameObject.h"

#include <utility>

namespace game
{
GameObject::GameObject()
{
	SetVisual(&Visual);
}

GameObject::~GameObject()
{
	SetVisual(nullptr);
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
	Visual.Attach(InVisualNode, [this]()
		{ OnVisualDetached(); });
	SetVisual(InVisualNode ? &Visual : nullptr);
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
} // namespace game
