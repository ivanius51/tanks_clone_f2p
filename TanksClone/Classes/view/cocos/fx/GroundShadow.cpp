#include "view/cocos/fx/GroundShadow.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "view/cocos/fx/ShadowLayer.h"
#include "view/cocos/fx/TankTilt.h"
#include "model/render/ShadowShape.h"
#include "services/DepthLook.h"
#include "view/cocos/fx/SpriteLight.h"

namespace game::view::cocos
{

namespace
{
	constexpr int ShadowZ = -10;
	// How many times its height an object's shadow swings away from a full-strength flash right next to it.
	constexpr float FlashShadowTiles = 3.0f;
	constexpr float DegreesToRadians = 3.14159265358979f / 180.0f;
	constexpr float MinNodeScale = 0.01f;
	// How many tiles up a caster drawn this much larger than its ground scale is (scale 1.5x = half a tile up).
	constexpr float AirTilesPerScale = 1.0f;
	constexpr GLubyte FullOpacity = 255;
	const char* const RefreshKey = "ground_shadow_refresh";
	const char* const SideName = "ground_side";
	constexpr int SideZ = -5;
	constexpr float ReleaseFadeSeconds = 0.3f;

	/** The screen offset turned into the caster's own space: back by its rotation (cocos turns clockwise), unscaled, unsquashed. */
	cocos2d::Vec2 ToCasterSpace(const cocos2d::Sprite& InCaster, const cocos2d::Vec2& InScreen, const float InSquash, const float InCasterScale)
	{
		const cocos2d::Vec2 Unsquashed(InScreen.x, InScreen.y / InSquash);
		return Unsquashed.rotateByAngle(cocos2d::Vec2::ZERO, InCaster.getRotation() * DegreesToRadians) / InCasterScale;
	}
}

void GroundShadow::Attach(cocos2d::Sprite& InCaster, const model::DepthCaster InKind)
{
	// Attaching again takes the caster's current scale as its ground scale (e.g. after it was sized to its tank).
	InCaster.removeChildByName(NodeName);
	cocos2d::Sprite* const Shadow = cocos2d::Sprite::create();
	Shadow->setName(NodeName);
	Shadow->setTag(static_cast<int>(InKind));
	InCaster.addChild(Shadow, ShadowZ);
	const float GroundScale = std::max(InCaster.getScaleX(), MinNodeScale);
	Refresh(*Shadow, InKind, GroundScale);
	Shadow->schedule([Shadow, InKind, GroundScale](float)
		{ Refresh(*Shadow, InKind, GroundScale); }, RefreshKey);
}

void GroundShadow::Rebase(cocos2d::Node& InCaster)
{
	auto* const Caster = dynamic_cast<cocos2d::Sprite*>(&InCaster);
	if (cocos2d::Sprite* const Shadow = Caster ? Find(InCaster) : nullptr)
	{
		Attach(*Caster, static_cast<model::DepthCaster>(Shadow->getTag()));
	}
}

void GroundShadow::Release(cocos2d::Node& InCaster)
{
	cocos2d::Sprite* const Shadow = Find(InCaster);
	if (!Shadow)
	{
		return;
	}
	Shadow->unschedule(RefreshKey);
	Shadow->runAction(cocos2d::Sequence::create(cocos2d::FadeOut::create(ReleaseFadeSeconds), cocos2d::RemoveSelf::create(), nullptr));
}

cocos2d::Sprite* GroundShadow::Find(const cocos2d::Node& InCaster)
{
	return static_cast<cocos2d::Sprite*>(InCaster.getChildByName(NodeName));
}

void GroundShadow::Refresh(cocos2d::Sprite& InShadow, const model::DepthCaster InKind, const float InGroundScale)
{
	auto* const Caster = static_cast<cocos2d::Sprite*>(InShadow.getParent());
	DepthLook& Depth = GameContext::Get<DepthLook>();
	const model::DepthLookSettings& Settings = Depth.GetSettings();
	const model::SceneLight& Light = Settings.GetLight();
	const float Squash = Caster ? UpdateTilt(*Caster, InKind) : 1.0f;
	if (!Caster || !Caster->getSpriteFrame() || !Depth.IsShadowEnabled() || Light.GetShadowOpacity() <= 0.0f)
	{
		InShadow.setVisible(false);
		return;
	}
	ShadowLayer* const Layer = ShadowLayer::GetCurrent();
	InShadow.setVisible(!Layer);
	if (Layer)
	{
		Layer->Register(InShadow, *Caster);
	}
	if (InShadow.getSpriteFrame() != Caster->getSpriteFrame())
	{
		InShadow.setSpriteFrame(Caster->getSpriteFrame());
	}
	const model::Color ShadowColor = Light.GetShadowColor();
	InShadow.setColor(cocos2d::Color3B(ShadowColor.R, ShadowColor.G, ShadowColor.B));
	InShadow.setOpacity(Layer ? FullOpacity : static_cast<GLubyte>(Light.GetShadowOpacity() * 255.0f));

	const float CasterScale = std::max(Caster->getScaleX(), MinNodeScale);
	const float AirTiles = std::max(0.0f, CasterScale / InGroundScale - 1.0f) * AirTilesPerScale;
	model::Vec2f Fall = Settings.GetSpriteShadow(Settings.GetHeights().GetCaster(InKind) + AirTiles) * TileSize;
	Fall = Fall + GetFlashPush(*Caster, Settings.GetHeights().GetCaster(InKind)) * Settings.GetLight().GetSpriteShadowLength();
	// A box caster is raised so that its lid sits on the face; the shadow is its child and would ride up with it, so it starts that much lower.
	const bool bBox = Squash < 1.0f && (InKind == model::DepthCaster::Crate || InKind == model::DepthCaster::Base || InKind == model::DepthCaster::Building);
	const float Lowered = bBox ? Caster->getContentSize().height * CasterScale * (1.0f - Squash) * 0.5f : 0.0f;
	const cocos2d::Vec2 Local = ToCasterSpace(*Caster, cocos2d::Vec2(Fall.X, Fall.Y - Lowered), Squash, CasterScale);
	const float ShadowScale = Settings.GetHeights().GetShadowScale(InKind) * InGroundScale / CasterScale;
	const cocos2d::Size Content = InShadow.getContentSize();
	// The silhouette is stretched along the fall like a wall's shadow: its near end stays under the object, the far end reaches where the copy used to float.
	const model::ShadowShape Shape = model::ShadowShape::Compute(model::Vec2f(Local.x, Local.y), model::Vec2f(Content.width * ShadowScale, Content.height * ShadowScale));
	InShadow.setPosition(cocos2d::Vec2(Caster->getContentSize().width * 0.5f, Caster->getContentSize().height * 0.5f) + cocos2d::Vec2(Shape.Offset.X, Shape.Offset.Y));
	InShadow.setScale(ShadowScale);
	if (Shape.Stretch > 1.0f)
	{
		const cocos2d::Mat4 Transform = MakeStretch(Shape, Content);
		InShadow.setAdditionalTransform(&Transform);
	}
	else
	{
		InShadow.setAdditionalTransform(nullptr);
	}
}

cocos2d::Mat4 GroundShadow::MakeStretch(const model::ShadowShape& InShape, const cocos2d::Size& InContent)
{
	const float Angle = std::atan2(InShape.Axis.Y, InShape.Axis.X);
	cocos2d::Mat4 ToCenter;
	cocos2d::Mat4::createTranslation(InContent.width * 0.5f, InContent.height * 0.5f, 0.0f, &ToCenter);
	cocos2d::Mat4 Turn;
	cocos2d::Mat4::createRotationZ(Angle, &Turn);
	cocos2d::Mat4 Stretch;
	cocos2d::Mat4::createScale(InShape.Stretch, 1.0f, 1.0f, &Stretch);
	cocos2d::Mat4 TurnBack;
	cocos2d::Mat4::createRotationZ(-Angle, &TurnBack);
	cocos2d::Mat4 FromCenter;
	cocos2d::Mat4::createTranslation(-InContent.width * 0.5f, -InContent.height * 0.5f, 0.0f, &FromCenter);
	return ToCenter * Turn * Stretch * TurnBack * FromCenter;
}

model::Vec2f GroundShadow::GetFlashPush(const cocos2d::Node& InCaster, const float InHeight)
{
	SpriteLight& Light = GameContext::Get<SpriteLight>();
	if (!Light.IsEnabled() || !InCaster.getParent())
	{
		return model::Vec2f(0.0f, 0.0f);
	}
	const cocos2d::Vec2 At = InCaster.getParent()->convertToWorldSpace(InCaster.getPosition());
	return Light.GetFlashes().GetShadowPush(model::Vec2f(At.x, At.y)) * (InHeight * TileSize * FlashShadowTiles);
}

float GroundShadow::UpdateTilt(cocos2d::Sprite& InCaster, const model::DepthCaster InKind)
{
	DepthLook& Depth = GameContext::Get<DepthLook>();
	const model::DepthLookSettings& Settings = Depth.GetSettings();
	cocos2d::Sprite* Side = static_cast<cocos2d::Sprite*>(InCaster.getChildByName(SideName));
	if (!Depth.IsTiltEnabled() || !Settings.GetHeights().IsTilted(InKind) || !InCaster.getSpriteFrame())
	{
		InCaster.setAdditionalTransform(nullptr);
		if (Side)
		{
			Side->setVisible(false);
		}
		return 1.0f;
	}
	const float Squash = Settings.GetCamera().GetSquash();
	const bool bBox = InKind == model::DepthCaster::Crate || InKind == model::DepthCaster::Base || InKind == model::DepthCaster::Building;
	cocos2d::Mat4 Tilt = TankTilt::MakeSquash(InCaster.getContentSize(), InCaster.getRotation(), Squash);
	if (bBox)
	{
		// The lid moves up so that it and the front face below it fill exactly the cell the box stands on.
		cocos2d::Mat4 Raise;
		cocos2d::Mat4::createTranslation(0.0f, InCaster.getContentSize().height * (1.0f - Squash) * 0.5f, 0.0f, &Raise);
		Tilt = Raise * Tilt;
	}
	InCaster.setAdditionalTransform(Tilt);
	if (!Side)
	{
		Side = cocos2d::Sprite::create();
		Side->setName(SideName);
		InCaster.addChild(Side, SideZ);
	}
	static const TankTiltSettings GTilt = TankTiltSettings::Load();
	if (Side->getSpriteFrame() != InCaster.getSpriteFrame())
	{
		Side->setSpriteFrame(InCaster.getSpriteFrame());
	}
	Side->setVisible(true);
	Side->setColor(GTilt.WallColor);
	if (bBox)
	{
		// In the caster's own space the lid starts at its bottom edge; the face hangs from there, as tall as the lid was squashed.
		Side->setAnchorPoint(cocos2d::Vec2(0.5f, 1.0f));
		Side->setScale(1.0f, (1.0f - Squash) / Squash);
		Side->setPosition(InCaster.getContentSize().width * 0.5f, 0.0f);
		return Squash;
	}
	const float CasterScale = std::max(InCaster.getScaleX(), MinNodeScale);
	const float SideHeight = Settings.GetCamera().GetSideHeight(Settings.GetHeights().GetCaster(InKind)) * TileSize;
	const cocos2d::Vec2 Center(InCaster.getContentSize().width * 0.5f, InCaster.getContentSize().height * 0.5f);
	Side->setPosition(Center + ToCasterSpace(InCaster, cocos2d::Vec2(0.0f, -SideHeight), Squash, CasterScale));
	return Squash;
}

} // namespace game::view::cocos
