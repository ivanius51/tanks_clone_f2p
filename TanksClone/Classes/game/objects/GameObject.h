#pragma once

#include "game/objects/GameObjectFwd.h"
#include "math/CCGeometry.h"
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
	// Layer that holds the object: new objects (bullets) are added beside it.
	cocos2d::Node* GetSpawnParent() const;
	/** Model position as a cocos2d::Vec2 for game code that has not moved to model::Vec2f yet. */
	model::Vec2f GetPosition() const override;
	float GetRotation() const override;
	cocos2d::Vec2 GetPositionVec2() const;
	void SetOnDestroyCallback(const TFunction<void(GameObject*)>& InOnDestroyCallback);
	void SetOnKilledCallback(const TFunction<void(GameObject&)>& InOnKilledCallback);

	/** Attaches the node as the object's view; the factory does it right after building the object. */
	void SetVisualNode(cocos2d::Node* InVisualNode);

protected:
	virtual bool Build() override = 0;
	virtual void OnDestroy() override;
	virtual void NotifyKilled() override;
	virtual void OnVisualDetached() override;

private:
	view::cocos::CocosObjectVisual Visual;
	TFunction<void(GameObject*)> OnDestroyCallback;
	TFunction<void(GameObject&)> OnKilledCallback;
};

using FGameObjectHandle = THandle<GameObject>;
} // namespace game
