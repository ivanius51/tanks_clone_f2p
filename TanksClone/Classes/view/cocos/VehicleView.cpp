#include "view/cocos/VehicleView.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "view/cocos/fx/GroundShadow.h"
#include "view/cocos/fx/ShadowLayer.h"
#include "view/cocos/fx/TankTilt.h"
#include "model/base/ConfigNode.h"
#include "model/base/SimulationClock.h"
#include "model/tilemerge/TileMergeSettings.h"
#include "services/ConfigRefs.h"
#include "core/ResourceIds.h"
#include "model/render/DepthHeights.h"
#include "services/DepthLook.h"
#include "view/cocos/fx/SpriteLight.h"
#include "ui/RenderOrder.h"
#include "model/base/ResourceId.h"
#include "model/render/TankColors.h"
#include "model/render/ShadowShape.h"
#include "model/base/MathTypes.h"

namespace game::view::cocos
{
namespace
{
	const char* const TurretLayerName = "turret";
	constexpr int ShieldTag = 9001;

	const view::cocos::TankTilt& GetTilt()
	{
		static const view::cocos::TankTilt Tilt(view::cocos::TankTiltSettings::Load());
		return Tilt;
	}
	constexpr GLubyte ShadowLayerOpacity = 255;
	const char* const TrackLayerNames[] = { "track_left", "track_right" };
	constexpr int SweepSteps = 3;
	constexpr float ShieldRadius = 25.0f; // in sprite pixels (the sprite is 32x32)
	constexpr float ShieldHitTime = 0.25f;
	constexpr float ShieldHitScale = 1.3f;
	// The contact ellipse: how much larger than the hull it is drawn, and how dark its seam is next to the light's shadow opacity.
	constexpr float ContactSizeFactor = 1.2f;
	constexpr float ContactStrength = 1.3f;
	constexpr int ContactTextureSize = 64;
	constexpr float ContactRingRadius = 0.77f;

	float SmoothStep(const float InFrom, const float InTo, const float InValue)
	{
		const float T = std::clamp((InValue - InFrom) / (InTo - InFrom), 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}

	/** A black ellipse whose alpha peaks in a thin ring (the seam under the hull's rim) and falls off fast outside it. */
	cocos2d::Texture2D* MakeContactTexture()
	{
		const std::string Key = "contact_shadow_ellipse";
		cocos2d::Texture2D* Cached = cocos2d::Director::getInstance()->getTextureCache()->getTextureForKey(Key);
		if (Cached)
		{
			return Cached;
		}
		std::vector<unsigned char> Pixels(static_cast<size_t>(ContactTextureSize) * ContactTextureSize * 4, 0);
		for (int Y = 0; Y < ContactTextureSize; ++Y)
		{
			for (int X = 0; X < ContactTextureSize; ++X)
			{
				const float Dx = (static_cast<float>(X) + 0.5f) / ContactTextureSize * 2.0f - 1.0f;
				const float Dy = (static_cast<float>(Y) + 0.5f) / ContactTextureSize * 2.0f - 1.0f;
				const float R = std::sqrt(Dx * Dx + Dy * Dy);
				const float Alpha = SmoothStep(0.3f, ContactRingRadius, R) * (1.0f - SmoothStep(ContactRingRadius, 1.0f, R));
				Pixels[(static_cast<size_t>(Y) * ContactTextureSize + X) * 4 + 3] = static_cast<unsigned char>(Alpha * 255.0f);
			}
		}
		auto* const Image = new cocos2d::Image();
		Image->initWithRawData(Pixels.data(), static_cast<ssize_t>(Pixels.size()), ContactTextureSize, ContactTextureSize, 8);
		cocos2d::Texture2D* const Texture = cocos2d::Director::getInstance()->getTextureCache()->addImage(Image, Key);
		Image->release();
		return Texture;
	}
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
	if (!Depth.IsTankShadowEnabled() || Settings.GetLight().GetShadowOpacity() <= 0.0f)
	{
		RemoveBodyShadow();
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
	view::cocos::ShadowLayer& Layer = view::cocos::ShadowLayer::Ensure(*Visual->getParent());
	Layer.Register(Shadow, *Visual);
	// A tank still fading in casts a shadow of the same strength.
	Shadow.setOpacity(Hull.getDisplayedOpacity());
	const bool bTiltLook = Depth.IsTiltEnabled();
	const float Height = Settings.GetHeights().GetCaster(model::EDepthCaster::Hull);
	// Without the tilted look the shadow falls as far as a wall's does; with it the sprite shadow is the shorter one.
	const model::Vec2f Fall = (bTiltLook ? Settings.GetSpriteShadow(Height) : Settings.GetScreenShadow(Settings.GetHeights().GetWall(model::EMergeMaterial::Brick))) * TileSize + view::cocos::GroundShadow::GetFlashPush(*Visual, Height) * Settings.GetLight().GetSpriteShadowLength();
	Shadow.setPosition(InPosition);
	Shadow.setRotation(Visual->getRotation());
	Shadow.setScale(Visual->getScaleX(), Visual->getScaleY());
	const bool bTilt = Depth.IsTiltEnabled();
	const float Squash = bTilt ? Settings.GetCamera().GetSquash() : 1.0f;
	// The tilted hull stands on its front face, so its shadow starts that much lower.
	const float Foot = bTilt ? Settings.GetCamera().GetSideHeight(Height) * TileSize : 0.0f;
	// The fall in the hull's own space: unsquashed, turned back and unscaled.
	const cocos2d::Vec2 Local = cocos2d::Vec2(Fall.X, (Fall.Y - Foot) / Squash).rotateByAngle(cocos2d::Vec2::ZERO, CC_DEGREES_TO_RADIANS(Visual->getRotation()))
								/ std::max(0.01f, Visual->getScaleX());
	SweepShadow(Hull, Shadow, Local);
	if (bTilt)
	{
		Shadow.setAdditionalTransform(view::cocos::TankTilt::MakeSquash(Shadow.getContentSize(), Shadow.getRotation(), Squash));
	}
	else
	{
		Shadow.setAdditionalTransform(nullptr);
	}
	Shadow.setVisible(false);
	if (!Depth.IsShadowEnabled())
	{
		UpdateContactShadow(Hull, InPosition);
	}
	else if (ContactShadowNode)
	{
		ContactShadowNode->removeFromParent();
		ContactShadowNode = nullptr;
	}
}

void VehicleView::SweepShadow(const cocos2d::Sprite& InHull, cocos2d::Sprite& OutShadow, const cocos2d::Vec2& InReach)
{
	// Copies from under the hull to the far end join into one solid shape; the shadow layer keeps overlaps from darkening.
	for (int Step = 1; Step <= SweepSteps; ++Step)
	{
		const std::string Name = "sweep_" + std::to_string(Step);
		cocos2d::Sprite* Copy = static_cast<cocos2d::Sprite*>(OutShadow.getChildByName(Name));
		if (!Copy)
		{
			Copy = cocos2d::Sprite::create();
			Copy->setName(Name);
			Copy->setAnchorPoint(cocos2d::Vec2::ZERO);
			Copy->setCascadeOpacityEnabled(true);
			Copy->setCascadeColorEnabled(true);
			for (const char* const TrackName : TrackLayerNames)
			{
				cocos2d::Sprite* const Piece = cocos2d::Sprite::create();
				Piece->setName(TrackName);
				Piece->setAnchorPoint(cocos2d::Vec2::ZERO);
				Copy->addChild(Piece);
			}
			OutShadow.addChild(Copy);
		}
		CopyShadowSilhouette(InHull, *Copy);
		Copy->setAnchorPoint(cocos2d::Vec2::ZERO);
		Copy->setPosition(InReach * (static_cast<float>(Step) / SweepSteps));
	}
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

void VehicleView::UpdateContactShadow(const cocos2d::Sprite& InHull, const cocos2d::Vec2& InPosition)
{
	if (!ContactShadowNode)
	{
		cocos2d::Sprite* const Contact = cocos2d::Sprite::createWithTexture(MakeContactTexture());
		Contact->setBlendFunc(cocos2d::BlendFunc::ALPHA_NON_PREMULTIPLIED);
		const_cast<cocos2d::Node*>(InHull.getParent())->addChild(Contact, view::cocos::GetZOrder(model::RenderLayer::GroundShadow) + 1);
		ContactShadowNode = Contact;
	}
	auto* const Contact = static_cast<cocos2d::Sprite*>(ContactShadowNode);
	// The ellipse is a little larger than the hull so that its darkest ring comes out right at the hull's rim.
	const cocos2d::Size Hull = InHull.getContentSize();
	const cocos2d::Size Texture = Contact->getContentSize();
	Contact->setPosition(InPosition);
	Contact->setRotation(InHull.getRotation());
	Contact->setScale(Hull.width * InHull.getScaleX() * ContactSizeFactor / Texture.width, Hull.height * InHull.getScaleY() * ContactSizeFactor / Texture.height);
	Contact->setOpacity(static_cast<GLubyte>(std::min(1.0f, GameContext::Get<DepthLook>().GetSettings().GetLight().GetShadowOpacity() * ContactStrength) * static_cast<float>(InHull.getDisplayedOpacity())));
	Contact->setVisible(InHull.isVisible());
}

void VehicleView::RemoveBodyShadow()
{
	if (ContactShadowNode)
	{
		ContactShadowNode->removeFromParent();
		ContactShadowNode = nullptr;
	}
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

const model::TankColorSettings& VehicleView::LoadColors()
{
	static const model::TankColorSettings Loaded = []()
	{
		const model::IConfigNode* const Slots = config_refs::GetConfig(ids::configs::TankLook).FindChild("slots");
		return Slots ? model::TankColorSettings::FromNode(*Slots) : model::TankColorSettings{};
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

void VehicleView::UpdateLight(cocos2d::Sprite& InHull, const int InColorSlot, const model::TankSlotColors* const InColors) const
{
	// Only vehicles with a turret layer are lit and tilted.
	if (!InHull.getChildByName(TurretLayerName))
	{
		return;
	}
	SpriteLight& Light = GameContext::Get<SpriteLight>();
	const model::TankSlotColors& SlotColors = LoadColors().GetSlot(InColorSlot);
	const model::TankSlotColors& Colors = InColors ? *InColors : SlotColors;
	const model::Color* const HullColor = Colors.bHull ? &Colors.Hull : (InColors && SlotColors.bHull ? &SlotColors.Hull : nullptr);
	const model::Color* const TurretColor = Colors.bTurret ? &Colors.Turret : (InColors && SlotColors.bTurret ? &SlotColors.Turret : nullptr);
	if (!Light.IsEnabled())
	{
		Light.ApplyRecolor(InHull, HullColor);
		if (auto* const Turret = static_cast<cocos2d::Sprite*>(InHull.getChildByName(TurretLayerName)))
		{
			Light.ApplyRecolor(*Turret, TurretColor);
		}
		return;
	}
	Light.Apply(InHull, InHull.getRotation(), model::LitClass::Tank, HullColor);
	if (auto* const Turret = static_cast<cocos2d::Sprite*>(InHull.getChildByName(TurretLayerName)))
	{
		Light.Apply(*Turret, InHull.getRotation() + Turret->getRotation(), model::LitClass::Tank, TurretColor);
	}
}
} // namespace game::view::cocos
