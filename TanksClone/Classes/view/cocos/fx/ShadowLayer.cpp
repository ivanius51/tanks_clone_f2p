#include "view/cocos/fx/ShadowLayer.h"

#include <algorithm>

#include "core/GameContext.h"
#include "services/DepthLook.h"
#include "ui/RenderOrder.h"

namespace game::view::cocos
{

namespace
{
	ShadowLayer* GCurrent{ nullptr };
	constexpr float MinLayerScale{ 0.1f };
}

ShadowLayer& ShadowLayer::Ensure(cocos2d::Node& InParent)
{
	if (ShadowLayer* const Existing = Find(InParent))
	{
		return *Existing;
	}
	auto* const Layer = new ShadowLayer();
	Layer->init();
	Layer->autorelease();
	Layer->setName(NodeName);
	InParent.addChild(Layer, view::cocos::GetZOrder(model::RenderLayer::GroundShadow));
	return *Layer;
}

ShadowLayer* ShadowLayer::Find(const cocos2d::Node& InParent)
{
	return static_cast<ShadowLayer*>(InParent.getChildByName(NodeName));
}

ShadowLayer* ShadowLayer::GetCurrent()
{
	return GCurrent;
}

ShadowLayer::~ShadowLayer()
{
	if (GCurrent == this)
	{
		GCurrent = nullptr;
	}
	if (Target)
	{
		Target->release();
		Display->release();
	}
}

bool ShadowLayer::init()
{
	return cocos2d::Node::init();
}

void ShadowLayer::onEnter()
{
	cocos2d::Node::onEnter();
	GCurrent = this;
}

void ShadowLayer::onExit()
{
	if (GCurrent == this)
	{
		GCurrent = nullptr;
	}
	Shadows.clear();
	Owners.clear();
	cocos2d::Node::onExit();
}

void ShadowLayer::Register(cocos2d::Sprite& InShadow, cocos2d::Node& InOwner)
{
	InShadow.setVisible(false);
	if (!IsRegistered(InShadow))
	{
		Shadows.pushBack(&InShadow);
		Owners.pushBack(&InOwner);
	}
}

void ShadowLayer::Unregister(cocos2d::Sprite& InShadow)
{
	const ssize_t Index{ Shadows.getIndex(&InShadow) };
	if (Index >= 0)
	{
		Shadows.erase(Index);
		Owners.erase(Index);
	}
}

bool ShadowLayer::IsRegistered(const cocos2d::Sprite& InShadow) const
{
	return Shadows.contains(const_cast<cocos2d::Sprite*>(&InShadow));
}

void ShadowLayer::DropOrphans()
{
	for (ssize_t Index = Shadows.size() - 1; Index >= 0; --Index)
	{
		cocos2d::Sprite* const Shadow = Shadows.at(Index);
		if (!Shadow->getParent() || !Shadow->getParent()->isRunning() || !Owners.at(Index)->isRunning())
		{
			Shadows.erase(Index);
			Owners.erase(Index);
		}
	}
}

void ShadowLayer::EnsureTarget(const float InScale)
{
	const cocos2d::Size Window{ cocos2d::Director::getInstance()->getWinSize() };
	const cocos2d::Size Wanted(std::max(1.0f, std::floor(Window.width * InScale)), std::max(1.0f, std::floor(Window.height * InScale)));
	if (Target && TargetSize.equals(Wanted))
	{
		return;
	}
	if (Target)
	{
		Target->release();
		Display->release();
	}
	TargetSize = Wanted;
	Target = cocos2d::RenderTexture::create(static_cast<int>(Wanted.width), static_cast<int>(Wanted.height), cocos2d::Texture2D::PixelFormat::RGBA8888);
	Target->retain();
	// With the camera's own matrix and the viewport set to the texture, the texture covers exactly the window at any size.
	Target->setKeepMatrix(true);
	Display = cocos2d::Sprite::createWithTexture(Target->getSprite()->getTexture());
	Display->retain();
	Display->setFlippedY(true);
	Display->setAnchorPoint(cocos2d::Vec2::ZERO);
	Display->setScale(Window.width / Wanted.width, Window.height / Wanted.height);
	Display->setBlendFunc(cocos2d::BlendFunc::ALPHA_PREMULTIPLIED);
}

void ShadowLayer::visit(cocos2d::Renderer* const InRenderer, const cocos2d::Mat4& InParentTransform, const uint32_t InParentFlags)
{
	cocos2d::Node::visit(InRenderer, InParentTransform, InParentFlags);
	DropOrphans();
	DepthLook& Depth{ GameContext::Get<DepthLook>() };
	const float Opacity{ Depth.GetSettings().GetLight().GetShadowOpacity() };
	if (Shadows.empty() || !isVisible() || !Depth.IsTankShadowEnabled() || Opacity <= 0.0f)
	{
		return;
	}
	EnsureTarget(std::max(Depth.GetSettings().GetShadowLayerScale(), MinLayerScale));

	// The play area clips with a stencil or scissor meant for the window; the off-screen pass must not be clipped by it.
	ClipOffCommand.init(getGlobalZOrder());
	ClipOffCommand.func = [this]()
	{
		bScissorWasOn = glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE;
		bStencilWasOn = glIsEnabled(GL_STENCIL_TEST) == GL_TRUE;
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_STENCIL_TEST);
	};
	InRenderer->addCommand(&ClipOffCommand);
	// The main traversal's transforms, not the nodes' world ones: they differ on a wide or large window (the same fix as HeightShadowLayer).
	const cocos2d::Mat4 FromWorld{ getParent() ? InParentTransform * getParent()->getNodeToWorldTransform().getInversed() : cocos2d::Mat4::IDENTITY };
	Target->beginWithClear(0.0f, 0.0f, 0.0f, 0.0f);
	for (ssize_t Index = 0; Index < Shadows.size(); ++Index)
	{
		cocos2d::Sprite* const Shadow = Shadows.at(Index);
		if (!Owners.at(Index)->isVisible())
		{
			continue;
		}
		Shadow->setVisible(true);
		Shadow->visit(InRenderer, FromWorld * Shadow->getParent()->getNodeToWorldTransform(), FLAGS_TRANSFORM_DIRTY);
		Shadow->setVisible(false);
	}
	Target->end();
	ClipRestoreCommand.init(getGlobalZOrder());
	ClipRestoreCommand.func = [this]()
	{
		if (bScissorWasOn)
		{
			glEnable(GL_SCISSOR_TEST);
		}
		if (bStencilWasOn)
		{
			glEnable(GL_STENCIL_TEST);
		}
	};
	InRenderer->addCommand(&ClipRestoreCommand);

	Display->setOpacity(static_cast<GLubyte>(Opacity * 255.0f));
	// The texture holds the window; the same step puts its quad over the window.
	Display->visit(InRenderer, FromWorld, FLAGS_TRANSFORM_DIRTY);
}

} // namespace game