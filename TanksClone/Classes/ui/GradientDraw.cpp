#include "ui/GradientDraw.h"

#include "model/render/Gradient.h"
#include "ui/ShapeNode.h"

namespace game::view::cocos
{

void FillGradientRect(ShapeNode* const InNode, const cocos2d::Size& InHalf, const float InRadius, const model::Gradient& InGradient)
{
	InNode->DrawMesh(model::BuildGradientRect(model::Vec2f(InHalf.width, InHalf.height), InRadius, InGradient));
}

} // namespace game::view::cocos
