#include "game/fx/GroundShadow.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/fx/ShadowLayer.h"
#include "game/fx/TankTilt.h"
#include "model/render/ShadowShape.h"
#include "services/DepthLook.h"

namespace game
{

namespace
{
	constexpr int ShadowZ = -10;
	constexpr float DegreesToRadians = 3.14159265358979f / 180.0f;
	constexpr float MinNodeScale = 0.01f;
	// How many tiles up a caster drawn this much larger than its ground scale is (scale 1.5x = half a tile up).
	constexpr float AirTilesPerScale = 1.0f;
	constexpr GLubyte FullOpacity = 255;
	const char* const RefreshKey = "ground_shadow_refresh";
	const char* const SideName = "ground_side";
	constexpr int SideZ = -5;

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
	InCaster.addChild(Shadow, ShadowZ);
	const float GroundScale = std::max(InCaster.getScaleX(), MinNodeScale);
	Refresh(*Shadow, InKind, GroundScale);
	Shadow->schedule([Shadow, InKind, GroundScale](float)
	{
		Refresh(*Shadow, InKind, GroundScale);
	}, RefreshKey);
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
	model::Vec2f Fall = Settings.GetScreenShadow(Settings.GetHeights().GetCaster(InKind) + AirTiles) * TileSize;
	// A low sun throws a shadow far away; a sprite shadow cut loose from its tank looks wrong, so it is shortened.
	Fall = Fall * LengthShare;
	const cocos2d::Vec2 Local = ToCasterSpace(*Caster, cocos2d::Vec2(Fall.X, Fall.Y), Squash, CasterScale);
	const float ShadowScale = Settings.GetHeights().GetShadowScale(InKind) * InGroundScale / CasterScale;
	const cocos2d::Size Content = InShadow.getContentSize();
	// The silhouette is stretched along the fall like a wall's shadow: its near end stays under the object, the far end reaches where the copy used to float.
	const model::ShadowShape Shape = model::ShadowShape::Compute(model::Vec2f(Local.x, Local.y), model::Vec2f(Content.width * ShadowScale, Content.height * ShadowScale));
	InShadow.setPosition(cocos2d::Vec2(Caster->getContentSize().width * 0.5f, Caster->getContentSize().height * 0.5f) + cocos2d::Vec2(Shape.Offset.X, Shape.Offset.Y));
	InShadow.setScale(ShadowScale);
	if (Shape.Stretch > 1.0f)
	{
		const float Angle = std::atan2(Shape.Axis.Y, Shape.Axis.X);
		cocos2d::Mat4 ToCenter;
		cocos2d::Mat4::createTranslation(Content.width * 0.5f, Content.height * 0.5f, 0.0f, &ToCenter);
		cocos2d::Mat4 Turn;
		cocos2d::Mat4::createRotationZ(Angle, &Turn);
		cocos2d::Mat4 Stretch;
		cocos2d::Mat4::createScale(Shape.Stretch, 1.0f, 1.0f, &Stretch);
		cocos2d::Mat4 TurnBack;
		cocos2d::Mat4::createRotationZ(-Angle, &TurnBack);
		cocos2d::Mat4 FromCenter;
		cocos2d::Mat4::createTranslation(-Content.width * 0.5f, -Content.height * 0.5f, 0.0f, &FromCenter);
		const cocos2d::Mat4 Transform = ToCenter * Turn * Stretch * TurnBack * FromCenter;
		InShadow.setAdditionalTransform(&Transform);
	}
	else
	{
		InShadow.setAdditionalTransform(nullptr);
	}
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
	InCaster.setAdditionalTransform(TankTilt::MakeSquash(InCaster.getContentSize(), InCaster.getRotation(), Squash));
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
	const float CasterScale = std::max(InCaster.getScaleX(), MinNodeScale);
	const float SideHeight = Settings.GetCamera().GetSideHeight(Settings.GetHeights().GetCaster(InKind)) * TileSize;
	const cocos2d::Vec2 Center(InCaster.getContentSize().width * 0.5f, InCaster.getContentSize().height * 0.5f);
	Side->setPosition(Center + ToCasterSpace(InCaster, cocos2d::Vec2(0.0f, -SideHeight), Squash, CasterScale));
	return Squash;
}

} // namespace game
