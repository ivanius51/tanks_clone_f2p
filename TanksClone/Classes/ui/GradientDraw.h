#pragma once

#include "cocos2d.h"

namespace game::model
{
struct Gradient;
}

namespace game::view::cocos
{
class ShapeNode;

// Fills a rectangle centred on the origin (InHalf is half its size) with rounded corners and a gradient.
void FillGradientRect(ShapeNode* InNode, const cocos2d::Size& InHalf, float InRadius, const model::Gradient& InGradient);

} // namespace game::view::cocos
