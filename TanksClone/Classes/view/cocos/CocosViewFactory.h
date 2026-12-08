#pragma once

#include <unordered_map>

#include "cocos2d.h"

#include "ports/IViewFactory.h"
#include "templates/TContainers.h"
#include "templates/TTemplateHelper.h"

namespace game::view::cocos
{
/** Object views as Cocos nodes: built from the object's config, or plain rectangles in headless runs; bullets' are reused. */
class CocosViewFactory : public ports::IViewFactory, public FNonCopyableNonMovable
{
public:
	CocosViewFactory() = default;
	~CocosViewFactory() override;

	bool Attach(GameObjectState& InObject, EObjectType InType, const model::JsonValue::Object& InData, ports::FViewLayer InLayer) override;
	void Release(const GameObjectState& InObject, bool bInReusable) override;
	ports::FViewLayer FindLayerOf(const GameObjectState& InObject) const override;
	void PlaySpawnFlash(ports::FViewLayer InLayer, const model::Vec2f& InPosition) override;
	void ClearPool() override;

	/** The node that draws InObject; null once its visual is gone. For view code and tests only. */
	cocos2d::Node* FindNode(const GameObjectState& InObject) const;

private:
	cocos2d::Node* TakeNode(EObjectType InType, ENodeType InNodeType, const model::JsonValue::Object& InData, cocos2d::Node* InParent);

	std::unordered_map<const GameObjectState*, cocos2d::Node*> Nodes;
	/** Nodes of destroyed bullets, each holding one retain. */
	TArray<cocos2d::Node*> NodePool;
};
} // namespace game::view::cocos
