#pragma once

#include "cocos2d.h"

#include "templates/TFunction.h"

namespace game::view::cocos
{
/**
 * Calls InTick every drawn frame while InOwner lives, also while the director is paused, which stops the scheduler:
 * the pause menu's buttons and hints must keep working. Remove the returned listener to stop.
 */
cocos2d::EventListener* AddFrameTicker(cocos2d::Node* InOwner, const TFunction<void(float), UiCallbackInlineSize>& InTick);
} // namespace game::view::cocos
