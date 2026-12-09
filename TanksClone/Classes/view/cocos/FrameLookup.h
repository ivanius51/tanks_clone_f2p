#pragma once

#include <string>

namespace cocos2d
{
class SpriteFrame;
}

namespace game::view::cocos
{
/**
 * Finds a sprite frame by name in the engine's frame cache. A frame no atlas holds is recorded as missing
 * (once) and replaced by a magenta and black checker frame, so it is never nullptr.
 */
cocos2d::SpriteFrame* FindFrame(const std::string& InName);

/** True for the checker frame that stands in for a missing one. */
bool IsPlaceholder(const cocos2d::SpriteFrame* InFrame);
} // namespace game::view::cocos
