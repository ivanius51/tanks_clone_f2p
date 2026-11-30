#pragma once

#include "game/objects/GameObjectFwd.h"
#include "templates/TFunction.h"
#include "templates/TRefCountedHandle.h"
#include "view/cocos/CocosObjectVisual.h"
#include "viewmodel/GameObjectState.h"

namespace game
{
/**
 * Temporary Cocos compatibility facade for gameplay classes being migrated from node-backed objects.
 */
class GameObject : public viewmodel::GameObjectState
{
public:
	GameObject();
	~GameObject() override;
	GameObject(const GameObject&) = delete;
	GameObject& operator=(const GameObject&) = delete;

	cocos2d::Node* GetVisualNode() const;
	void SetOnDestroyCallback(const TFunction<void(GameObject*)>& InOnDestroyCallback);
	void SetOnKilledCallback(const TFunction<void(GameObject&)>& InOnKilledCallback);

protected:
	void SetVisualNode(cocos2d::Node* InVisualNode);
	virtual bool Build() = 0;
	void OnDestroy() override;
	void NotifyKilled() override;

private:
	view::cocos::CocosObjectVisual Visual;
	TFunction<void(GameObject*)> OnDestroyCallback;
	TFunction<void(GameObject&)> OnKilledCallback;
};

using FGameObjectHandle = THandle<GameObject>;
} // namespace game
