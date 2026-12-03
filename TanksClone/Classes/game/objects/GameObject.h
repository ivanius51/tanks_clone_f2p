#pragma once

#include "game/objects/GameObjectFwd.h"
#include "math/CCGeometry.h"
#include "templates/TFunction.h"
#include "templates/TRefCountedHandle.h"
#include "viewmodel/GameObjectState.h"

namespace game
{
/**
 * The gameplay-layer object: the view-state with the destroy and kill callbacks. It holds no node; the factory builds and hands over the visual.
 */
class GameObject : public viewmodel::GameObjectState
{
public:
	GameObject();
	~GameObject() override;
	GameObject(const GameObject&) = delete;
	GameObject& operator=(const GameObject&) = delete;

	/** Model position as a cocos2d::Vec2 for game code that has not moved to model::Vec2f yet. */
	cocos2d::Vec2 GetPositionVec2() const;
	void SetOnDestroyCallback(const TFunction<void(GameObject*)>& InOnDestroyCallback);
	void SetOnKilledCallback(const TFunction<void(GameObject&)>& InOnKilledCallback);

protected:
	virtual bool Build() override = 0;
	virtual void OnDestroy() override;
	virtual void NotifyKilled() override;
	virtual void OnVisualDetached() override;

private:
	TFunction<void(GameObject*)> OnDestroyCallback;
	TFunction<void(GameObject&)> OnKilledCallback;
};

using FGameObjectHandle = THandle<GameObject>;
} // namespace game
