#include "game/GroundShadow.h"

#include <algorithm>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ShadowLayer.h"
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
	if ( !Caster || !Caster->getSpriteFrame() || !Depth.IsShadowEnabled() || Light.GetShadowOpacity() <= 0.0f )
	{
		InShadow.setVisible(false);
		return;
	}
	ShadowLayer* const Layer = ShadowLayer::GetCurrent();
	InShadow.setVisible(!Layer);
	if ( Layer )
	{
		Layer->Register(InShadow, *Caster);
	}
	if ( InShadow.getSpriteFrame() != Caster->getSpriteFrame() )
	{
		InShadow.setSpriteFrame(Caster->getSpriteFrame());
	}
	const model::Color ShadowColor = Light.GetShadowColor();
	InShadow.setColor(cocos2d::Color3B(ShadowColor.R, ShadowColor.G, ShadowColor.B));
	InShadow.setOpacity(Layer ? FullOpacity : static_cast<GLubyte>(Light.GetShadowOpacity() * 255.0f));

	const float CasterScale = std::max(Caster->getScaleX(), MinNodeScale);
	const float AirTiles = std::max(0.0f, CasterScale / InGroundScale - 1.0f) * AirTilesPerScale;
	const model::Vec2f Fall = Settings.GetScreenShadow(Settings.GetHeights().GetCaster(InKind) + AirTiles) * TileSize;
	// The screen offset in the caster's own space: turned back by its rotation (cocos turns clockwise), unscaled.
	const cocos2d::Vec2 Local = cocos2d::Vec2(Fall.X, Fall.Y).rotateByAngle(cocos2d::Vec2::ZERO, Caster->getRotation() * DegreesToRadians) / CasterScale;
	InShadow.setPosition(cocos2d::Vec2(Caster->getContentSize().width * 0.5f, Caster->getContentSize().height * 0.5f) + Local);
	InShadow.setScale(Settings.GetHeights().GetShadowScale(InKind) * InGroundScale / CasterScale);
}

} // namespace game
