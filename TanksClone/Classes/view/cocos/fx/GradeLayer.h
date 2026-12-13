#pragma once

#include "cocos2d.h"

namespace game::view::cocos
{
/**
 * Colors the ground, walls and everything under it: a quad that multiplies what is already drawn by the world grade
 * (ground tint, night, snow-blue). It follows the play window each frame, so it lies in the world layer at the grade depth
 * and glows drawn above it stay unaffected. Hidden while the grade is neutral.
 */
class GradeLayer : public cocos2d::LayerColor
{
public:
	/** The window is InView's own rectangle of InViewSize; the layer's parent holds it in its coordinates. */
	static GradeLayer* Create(const cocos2d::Node& InView, const cocos2d::Size& InViewSize);

	void visit(cocos2d::Renderer* InRenderer, const cocos2d::Mat4& InParentTransform, uint32_t InParentFlags) override;

private:
	void FollowView();

	const cocos2d::Node* View{ nullptr };
	cocos2d::Size ViewSize;
};
} // namespace game::view::cocos
