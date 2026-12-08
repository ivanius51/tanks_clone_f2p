#include "view/cocos/VehicleView.h"

#include <string>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/fx/GroundShadow.h"
#include "game/fx/ShadowLayer.h"
#include "model/render/ShadowShape.h"
#include "game/fx/TankTilt.h"
#include "model/base/ConfigNode.h"
#include "model/base/SimulationClock.h"
#include "services/ConfigRefs.h"
#include "core/ResourceIds.h"
#include "model/render/DepthHeights.h"
#include "services/DepthLook.h"
#include "services/SpriteLight.h"
#include "ui/RenderOrder.h"

namespace game::view::cocos
{
namespace
{
	const char* const TurretLayerName = "turret";
	constexpr int ShieldTag = 9001;

	const TankTilt& GetTilt()
	{
		static const TankTilt Tilt(TankTiltSettings::Load());
		return Tilt;
	}
	constexpr GLubyte ShadowLayerOpacity = 255;
	const char* const TrackLayerNames[] = { "track_left", "track_right" };
	constexpr float ShieldRadius = 25.0f; // in sprite pixels (the sprite is 32x32)
	constexpr float ShieldHitTime = 0.25f;
	constexpr float ShieldHitScale = 1.3f;
}

void VehicleView::PlayShieldHit(cocos2d::Node* const InNode)
{
	auto CurrentVisualNode = InNode;
	if (!CurrentVisualNode || !CurrentVisualNode->getChildByTag(ShieldTag))
	{
		return;
	}
	const cocos2d::Vec2 Center(CurrentVisualNode->getContentSize().width / 2, CurrentVisualNode->getContentSize().height / 2);
	auto Ripple = cocos2d::DrawNode::create();
	Ripple->drawSolidCircle(Center, ShieldRadius, 0.0f, 36, cocos2d::Color4F(0.7f, 0.9f, 1.0f, 0.35f));
	Ripple->drawCircle(Center, ShieldRadius, 0.0f, 36, false, cocos2d::Color4F(1.0f, 1.0f, 1.0f, 1.0f));
	Ripple->setContentSize(CurrentVisualNode->getContentSize());
	Ripple->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
	Ripple->setPosition(Center);
	Ripple->runAction(cocos2d::Sequence::create(
		cocos2d::Spawn::createWithTwoActions(cocos2d::ScaleTo::create(ShieldHitTime, ShieldHitScale), cocos2d::FadeOut::create(ShieldHitTime)),
		cocos2d::RemoveSelf::create(), nullptr));
	CurrentVisualNode->addChild(Ripple, 11);
}

void VehicleView::UpdateBodyShadow(cocos2d::Node* const InNode, const cocos2d::Vec2& InPosition)
{
	cocos2d::Node* const Visual = InNode;
	if (!Visual || !Visual->getParent())
	{
		return;
	}
	DepthLook& Depth = GameContext::Get<DepthLook>();
	const model::DepthLookSettings& Settings = Depth.GetSettings();
	if (!Depth.IsShadowEnabled() || Settings.GetLight().GetShadowOpacity() <= 0.0f)
	{
		if (BodyShadowNode)
		{
			BodyShadowNode->removeFromParent();
			BodyShadowNode = nullptr;
		}
		return;
	}
	cocos2d::Sprite& Hull = *static_cast<cocos2d::Sprite*>(Visual);
	if (!BodyShadowNode)
	{
		cocos2d::Sprite* const Shadow = cocos2d::Sprite::create();
		Shadow->setCascadeOpacityEnabled(true);
		Shadow->setCascadeColorEnabled(true);
		for (const char* const TrackName : TrackLayerNames)
		{
			cocos2d::Sprite* const Piece = cocos2d::Sprite::create();
			Piece->setName(TrackName);
			Piece->setAnchorPoint(cocos2d::Vec2::ZERO);
			Shadow->addChild(Piece);
		}
		Visual->getParent()->addChild(Shadow, view::cocos::GetZOrder(model::RenderLayer::GroundShadow));
		BodyShadowNode = Shadow;
	}
	cocos2d::Sprite& Shadow = *static_cast<cocos2d::Sprite*>(BodyShadowNode);
	CopyShadowSilhouette(Hull, Shadow);
	const model::Color ShadowColor = Settings.GetLight().GetShadowColor();
	Shadow.setColor(cocos2d::Color3B(ShadowColor.R, ShadowColor.G, ShadowColor.B));
	ShadowLayer& Layer = ShadowLayer::Ensure(*Visual->getParent());
	Layer.Register(Shadow, *Visual);
	Shadow.setOpacity(ShadowLayerOpacity);
	const model::DepthHeights& Heights = Settings.GetHeights();
	const float Height = Heights.GetCaster(model::DepthCaster::Hull) + Heights.GetCaster(model::DepthCaster::Turret);
	const model::Vec2f Fall = Settings.GetScreenShadow(Height) * TileSize + GroundShadow::GetFlashPush(*Visual, Height);
	Shadow.setPosition(InPosition);
	Shadow.setRotation(Visual->getRotation());
	Shadow.setScale(Visual->getScaleX(), Visual->getScaleY());
	const float Squash = Depth.IsTiltEnabled() ? Settings.GetCamera().GetSquash() : 1.0f;
	// The fall in the hull's own space: unsquashed, turned back and unscaled.
	const cocos2d::Vec2 Local = cocos2d::Vec2(Fall.X, Fall.Y / Squash).rotateByAngle(cocos2d::Vec2::ZERO, CC_DEGREES_TO_RADIANS(Visual->getRotation()))
		/ std::max(0.01f, Visual->getScaleX());
	const cocos2d::Size Content = Shadow.getContentSize();
	const model::ShadowShape Shape = model::ShadowShape::Compute(model::Vec2f(Local.x, Local.y), model::Vec2f(Content.width, Content.height));
	cocos2d::Mat4 Move;
	cocos2d::Mat4::createTranslation(Shape.Offset.X, Shape.Offset.Y, 0.0f, &Move);
	cocos2d::Mat4 Transform = Move * GroundShadow::MakeStretch(Shape, Content);
	if (Depth.IsTiltEnabled())
	{
		Transform = TankTilt::MakeSquash(Content, Shadow.getRotation(), Squash) * Transform;
	}
	Shadow.setAdditionalTransform(&Transform);
	Shadow.setVisible(false);
}

void VehicleView::CopyShadowSilhouette(const cocos2d::Sprite& InHull, cocos2d::Sprite& OutShadow)
{
	if (OutShadow.getSpriteFrame() != InHull.getSpriteFrame())
	{
		OutShadow.setSpriteFrame(InHull.getSpriteFrame());
	}
	OutShadow.setAnchorPoint(InHull.getAnchorPoint());
	for (const char* const TrackName : TrackLayerNames)
	{
		const cocos2d::Sprite* const Track = static_cast<const cocos2d::Sprite*>(InHull.getChildByName(TrackName));
		cocos2d::Sprite* const Piece = static_cast<cocos2d::Sprite*>(OutShadow.getChildByName(TrackName));
		if (!Piece)
		{
			continue;
		}
		Piece->setVisible(Track != nullptr);
		if (!Track)
		{
			continue;
		}
		if (Piece->getSpriteFrame() != Track->getSpriteFrame())
		{
			Piece->setSpriteFrame(Track->getSpriteFrame());
		}
		Piece->setPosition(Track->getPosition());
	}
}

void VehicleView::SetShield(cocos2d::Node* const InNode, const bool bInOn)
{
	auto CurrentVisualNode = InNode;
	if (!CurrentVisualNode)
	{
		return;
	}

	cocos2d::Node* Bubble = CurrentVisualNode->getChildByTag(ShieldTag);
	if (bInOn && !Bubble)
	{
		const cocos2d::Vec2 Center(CurrentVisualNode->getContentSize().width / 2, CurrentVisualNode->getContentSize().height / 2);
		auto Draw = cocos2d::DrawNode::create();
		Draw->drawSolidCircle(Center, ShieldRadius, 0.0f, 36, cocos2d::Color4F(0.35f, 0.65f, 1.0f, 0.25f));
		Draw->drawCircle(Center, ShieldRadius, 0.0f, 36, false, cocos2d::Color4F(0.65f, 0.88f, 1.0f, 0.95f));
		Draw->drawCircle(Center, ShieldRadius - 2.0f, 0.0f, 36, false, cocos2d::Color4F(0.5f, 0.8f, 1.0f, 0.5f));
		Draw->setTag(ShieldTag);
		Draw->setPosition(cocos2d::Vec2::ZERO);
		Draw->runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(
			cocos2d::ScaleTo::create(0.45f, 1.07f), cocos2d::ScaleTo::create(0.45f, 1.0f), nullptr)));
		Draw->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
		CurrentVisualNode->addChild(Draw, 10);
	}
	else if (!bInOn && Bubble)
	{
		Bubble->removeFromParent();
	}
}

void VehicleView::RemoveBodyShadow()
{
	if (BodyShadowNode)
	{
		BodyShadowNode->removeFromParent();
		BodyShadowNode = nullptr;
	}
}

void VehicleView::ShowWeaponTurret(cocos2d::Node* const InNode, const std::string_view InTexturePath, const std::string_view InWeaponId)
{
	cocos2d::Sprite* const Turret = InNode ? static_cast<cocos2d::Sprite*>(InNode->getChildByName(TurretLayerName)) : nullptr;
	if (!Turret)
	{
		return;
	}
	const std::string DefaultFrame = std::string(InTexturePath) + "_" + TurretLayerName;
	cocos2d::SpriteFrameCache* const FrameCache = cocos2d::SpriteFrameCache::getInstance();
	cocos2d::SpriteFrame* Frame = FrameCache->getSpriteFrameByName(DefaultFrame + "_" + std::string(InWeaponId));
	if (!Frame)
	{
		Frame = FrameCache->getSpriteFrameByName(DefaultFrame);
	}
	if (Frame && Frame != Turret->getSpriteFrame())
	{
		Turret->setSpriteFrame(Frame);
	}
}

const model::HullMotionSettings& VehicleView::LoadMotion()
{
	static const model::HullMotionSettings Loaded = []()
	{
		model::HullMotionSettings Result;
		if (const model::IConfigNode* const Node = config_refs::GetConfig(ids::configs::TankLook).FindChild("motion"))
		{
			Result.RecoilTiles = Node->GetValueOr("recoil_tiles", Result.RecoilTiles);
			Result.RecoilReturnSeconds = Node->GetValueOr("recoil_return_seconds", Result.RecoilReturnSeconds);
			Result.LeanTilesPerSpeed = Node->GetValueOr("lean_tiles_per_speed", Result.LeanTilesPerSpeed);
			Result.LeanSeconds = Node->GetValueOr("lean_seconds", Result.LeanSeconds);
			Result.MaxTiles = Node->GetValueOr("max_tiles", Result.MaxTiles);
		}
		return Result;
	}();
	return Loaded;
}

void VehicleView::Kick(const model::Vec2f& InShotDirection)
{
	Motion.Kick(InShotDirection);
}

model::Vec2f VehicleView::UpdateMotion(const cocos2d::Vec2& InPosition)
{
	const double Now = GameContext::Get<model::SimulationClock>().GetNow();
	const float Delta = static_cast<float>(Now - LastTime);
	if (LastTime >= 0.0 && Delta > 0.0f)
	{
		const cocos2d::Vec2 Velocity = (InPosition - LastPosition) / (Delta * TileSize);
		Motion.Update(Delta, model::Vec2f(Velocity.x, Velocity.y));
	}
	LastPosition = InPosition;
	LastTime = Now;
	return Motion.GetOffset();
}

void VehicleView::UpdateTilt(cocos2d::Sprite& InHull)
{
	// Only vehicles with a turret layer are lit and tilted.
	if (!InHull.getChildByName(TurretLayerName))
	{
		return;
	}
	DepthLook& Depth = GameContext::Get<DepthLook>();
	if (Depth.IsTiltEnabled())
	{
		GetTilt().Update(InHull, Depth.GetSettings(), TileSize, UpdateMotion(InHull.getPosition()));
	}
	else if (InHull.getChildByName("tilt_wall_hull"))
	{
		GetTilt().Clear(InHull);
	}
}

cocos2d::Vec2 VehicleView::TiltMuzzle(cocos2d::Sprite& InHull, const cocos2d::Vec2& InMuzzle) const
{
	DepthLook& Depth = GameContext::Get<DepthLook>();
	return Depth.IsTiltEnabled() ? GetTilt().ScreenMuzzle(InHull, InMuzzle, Depth.GetSettings(), TileSize) : InMuzzle;
}

void VehicleView::UpdateLight(cocos2d::Sprite& InHull) const
{
	// Only vehicles with a turret layer are lit and tilted.
	if (!InHull.getChildByName(TurretLayerName))
	{
		return;
	}
	SpriteLight& Light = GameContext::Get<SpriteLight>();
	Light.Apply(InHull, InHull.getRotation());
	if (auto* const Turret = static_cast<cocos2d::Sprite*>(InHull.getChildByName(TurretLayerName)))
	{
		Light.Apply(*Turret, InHull.getRotation() + Turret->getRotation());
	}
}
} // namespace game::view::cocos
