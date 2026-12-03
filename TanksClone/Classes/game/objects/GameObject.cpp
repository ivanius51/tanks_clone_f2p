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

void GameObject::SetOnDestroyCallback(const TFunction<void(GameObject*)>& InOnDestroyCallback)
{
	OnDestroyCallback = InOnDestroyCallback;
}

void GameObject::SetOnKilledCallback(const TFunction<void(GameObject&)>& InOnKilledCallback)
{
	OnKilledCallback = InOnKilledCallback;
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
