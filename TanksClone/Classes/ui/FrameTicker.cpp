#include "ui/FrameTicker.h"

namespace game::view::cocos
{

cocos2d::EventListener* AddFrameTicker(cocos2d::Node* const InOwner, const TFunction<void(float), UiCallbackInlineSize>& InTick)
{
	const auto Tick{ MakeSharedValue<const TFunction<void(float), UiCallbackInlineSize>>(InTick) };
	auto* const Listener = cocos2d::EventListenerCustom::create(cocos2d::Director::EVENT_AFTER_DRAW, [Tick](cocos2d::EventCustom*)
		{ Tick->Get()(cocos2d::Director::getInstance()->getDeltaTime()); });
	InOwner->getEventDispatcher()->addEventListenerWithSceneGraphPriority(Listener, InOwner);
	return Listener;
}

} // namespace game::view::cocos
