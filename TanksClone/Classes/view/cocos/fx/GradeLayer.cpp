#include "view/cocos/fx/GradeLayer.h"

#include "core/GameContext.h"
#include "model/render/WorldGrade.h"
#include "services/DepthLook.h"
#include "ui/CocosConvert.h"

namespace game::view::cocos
{
GradeLayer* GradeLayer::Create(const cocos2d::Node& InView, const cocos2d::Size& InViewSize)
{
	auto* const Layer = new GradeLayer();
	if (!Layer->initWithColor(cocos2d::Color4B::WHITE, InViewSize.width, InViewSize.height))
	{
		delete Layer;
		return nullptr;
	}
	Layer->autorelease();
	Layer->View = &InView;
	Layer->ViewSize = InViewSize;
	// Source times destination: each channel of what is under the quad is scaled by the grade color.
	Layer->setBlendFunc({ GL_DST_COLOR, GL_ZERO });
	return Layer;
}

void GradeLayer::visit(cocos2d::Renderer* const InRenderer, const cocos2d::Mat4& InParentTransform, const uint32_t InParentFlags)
{
	const model::Color Grade{ GameContext::Get<DepthLook>().GetWorldGrade() };
	if (model::WorldGrade::IsNeutral(Grade))
	{
		return;
	}
	setColor(view::cocos::ToCocos3B(Grade));
	FollowView();
	cocos2d::LayerColor::visit(InRenderer, InParentTransform, InParentFlags);
}

void GradeLayer::FollowView()
{
	cocos2d::Node* const Parent = getParent();
	if (!Parent || !View)
	{
		return;
	}
	const cocos2d::Vec2 Low{ Parent->convertToNodeSpace(View->convertToWorldSpace(cocos2d::Vec2::ZERO)) };
	const cocos2d::Vec2 High{ Parent->convertToNodeSpace(View->convertToWorldSpace(cocos2d::Vec2(ViewSize.width, ViewSize.height))) };
	const cocos2d::Size Wanted(High.x - Low.x, High.y - Low.y);
	if (!getPosition().equals(Low))
	{
		setPosition(Low);
	}
	if (!getContentSize().equals(Wanted))
	{
		setContentSize(Wanted);
	}
}
} // namespace game::view::cocos
