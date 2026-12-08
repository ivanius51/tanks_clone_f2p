#pragma once

#include "core/GameContext.h"
#include "view/cocos/CocosViewFactory.h"

namespace game::tests
{
/** The Cocos node that draws a game object, for tests that look at what is on screen. */
inline cocos2d::Node* NodeOf(const GameObjectState& InObject)
{
	return GameContext::Get().GetManager<view::cocos::CocosViewFactory>().FindNode(InObject);
}
} // namespace game::tests
