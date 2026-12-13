#include "view/cocos/fx/GroundShadow.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "view/cocos/fx/ShadowLayer.h"
#include "view/cocos/fx/TankTilt.h"
#include "model/render/ShadowShape.h"
#include "model/render/DepthHeights.h"
#include "services/DepthLook.h"
#include "view/cocos/fx/SpriteLight.h"

namespace game::view::cocos
{

namespace
{
	constexpr int ShadowZ{ -10 };
	// How many times its height an object's shadow swings away from a full-strength flash right next to it.
	constexpr float FlashShadowTiles{ 3.0f };
	constexpr float DegreesToRadians{ 3.14159265358979f / 180.0f };
	constexpr float MinNodeScale{ 0.01f };
	// How many tiles up a caster drawn this much larger than its ground scale is (scale 1.5x = half a tile up).
	constexpr float AirTilesPerScale{ 1.0f };
	constexpr GLubyte FullOpacity{ 255 };
	const char* const RefreshKey = "ground_shadow_refresh";
	const char* const SideName = "ground_side";
	constexpr int SideZ{ -5 };
	constexpr float ReleaseFadeSeconds{ 0.3f };

	/** The screen offset turned into the caster's own space: back by its rotation (cocos turns clockwise), unscaled, unsquashed. */
	cocos2d::Vec2 ToCasterSpace(const cocos2d::Sprite& InCaster, const cocos2d::Vec2& InScreen, const float InSquash, const float InCasterScale)
	{
		const cocos2d::Vec2 Unsquashed(InScreen.x, InScreen.y / InSquash);
		return Unsquashed.rotateByAngle(cocos2d::Vec2::ZERO, InCaster.getRotation() * DegreesToRadians) / InCasterScale;
	}
}

namespace
{
	class ShareBox : public cocos2d::Ref
	{
	public:
		float Value{ 1.0f };
		bool bRuin{ false };
	};
	const char* const PolyName = "building_poly";
	constexpr float WornHeightShare{ 0.3f };
	// A fallen building's broken ring: how tall it stands next to the whole building, and how thick it is of the side.
	constexpr float RuinHeightShare{ 0.22f };
	constexpr float RuinRingShare{ 0.125f };
	const char* const RuinStripName = "ruin_strip";
	constexpr int RuinStrips{ 4 };

	float CrossOf(const cocos2d::Vec2& InO, const cocos2d::Vec2& InA, const cocos2d::Vec2& InB)
	{
		return (InA.x - InO.x) * (InB.y - InO.y) - (InA.y - InO.y) * (InB.x - InO.x);
	}

	/** Convex hull (monotone chain), counter-clockwise. */
	std::vector<cocos2d::Vec2> HullOf(std::vector<cocos2d::Vec2> InPoints)
	{
		std::sort(InPoints.begin(), InPoints.end(), [](const cocos2d::Vec2& InA, const cocos2d::Vec2& InB)
			{ return InA.x < InB.x || (InA.x == InB.x && InA.y < InB.y); });
		std::vector<cocos2d::Vec2> Hull(InPoints.size() * 2);
		size_t Count{ 0 };
		for (size_t Index = 0; Index < InPoints.size(); ++Index)
		{
			while (Count >= 2 && CrossOf(Hull[Count - 2], Hull[Count - 1], InPoints[Index]) <= 0.0f)
			{
				--Count;
			}
			Hull[Count++] = InPoints[Index];
		}
		for (size_t Index = InPoints.size() - 1, Floor = Count + 1; Index > 0; --Index)
		{
			while (Count >= Floor && CrossOf(Hull[Count - 2], Hull[Count - 1], InPoints[Index - 1]) <= 0.0f)
			{
				--Count;
			}
			Hull[Count++] = InPoints[Index - 1];
		}
		Hull.resize(Count > 1 ? Count - 1 : Count);
		return Hull;
	}
}

void GroundShadow::Attach(cocos2d::Sprite& InCaster, const model::EDepthCaster InKind)
{
	// Attaching again takes the caster's current scale as its ground scale (e.g. after it was sized to its tank).
	InCaster.removeChildByName(NodeName);
	InCaster.removeChildByName(HeightProxyName);
	cocos2d::Sprite* const Shadow = cocos2d::Sprite::create();
	Shadow->setName(NodeName);
	Shadow->setTag(static_cast<int>(InKind));
	InCaster.addChild(Shadow, ShadowZ);
	if (InKind == model::EDepthCaster::Building)
	{
		cocos2d::Sprite* const Proxy = cocos2d::Sprite::create();
		Proxy->setName(HeightProxyName);
		Proxy->setAnchorPoint(cocos2d::Vec2::ZERO);
		Proxy->setPosition(cocos2d::Vec2::ZERO);
		Proxy->setBlendFunc(cocos2d::BlendFunc::DISABLE);
		Proxy->setVisible(false);
		InCaster.addChild(Proxy, ShadowZ);
	}
	const float GroundScale{ std::max(InCaster.getScaleX(), MinNodeScale) };
	Refresh(*Shadow, InKind, GroundScale);
	Shadow->schedule([Shadow, InKind, GroundScale](float)
		{ Refresh(*Shadow, InKind, GroundScale); }, RefreshKey);
}

void GroundShadow::Rebase(cocos2d::Node& InCaster)
{
	auto* const Caster = dynamic_cast<cocos2d::Sprite*>(&InCaster);
	if (cocos2d::Sprite* const Shadow = Caster ? Find(InCaster) : nullptr)
	{
		Attach(*Caster, static_cast<model::EDepthCaster>(Shadow->getTag()));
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

bool GroundShadow::GetKind(const cocos2d::Node& InCaster, model::EDepthCaster& OutKind)
{
	const cocos2d::Sprite* const Shadow = Find(InCaster);
	if (!Shadow)
	{
		return false;
	}
	OutKind = static_cast<model::EDepthCaster>(Shadow->getTag());
	return true;
}

void GroundShadow::SetBuildingShare(cocos2d::Node& InCaster, const float InShare)
{
	cocos2d::Sprite* const Shadow = Find(InCaster);
	if (!Shadow)
	{
		return;
	}
	auto* Box{ dynamic_cast<ShareBox*>(Shadow->getUserObject()) };
	if (!Box)
	{
		Box = new ShareBox();
		Shadow->setUserObject(Box);
		Box->release();
	}
	Box->Value = WornHeightShare + (1.0f - WornHeightShare) * std::clamp(InShare, 0.0f, 1.0f);
}

void GroundShadow::LeaveRuin(cocos2d::Node& InBlock, const float InSeconds)
{
	cocos2d::Node* const Layer = InBlock.getParent();
	if (!Layer || !GameContext::Get<DepthLook>().IsShadowEnabled())
	{
		return;
	}
	cocos2d::Sprite* const Ruin = cocos2d::Sprite::create();
	Ruin->setContentSize(InBlock.getContentSize());
	Ruin->setAnchorPoint(InBlock.getAnchorPoint());
	Ruin->setPosition(InBlock.getPosition());
	Ruin->setScale(InBlock.getScaleX(), InBlock.getScaleY());
	Layer->addChild(Ruin, InBlock.getLocalZOrder());
	Attach(*Ruin, model::EDepthCaster::Building);
	if (cocos2d::Sprite* const Shadow = Find(*Ruin))
	{
		auto* const Box = new ShareBox();
		Box->Value = RuinHeightShare;
		Box->bRuin = true;
		Shadow->setUserObject(Box);
		Box->release();
	}
	Ruin->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(std::max(InSeconds, 0.1f)), cocos2d::RemoveSelf::create(), nullptr));
}

cocos2d::Sprite* GroundShadow::FindHeightProxy(const cocos2d::Node& InCaster)
{
	return static_cast<cocos2d::Sprite*>(InCaster.getChildByName(HeightProxyName));
}

cocos2d::Sprite* GroundShadow::Find(const cocos2d::Node& InCaster)
{
	return static_cast<cocos2d::Sprite*>(InCaster.getChildByName(NodeName));
}

void GroundShadow::Refresh(cocos2d::Sprite& InShadow, const model::EDepthCaster InKind, const float InGroundScale)
{
	auto* const Caster = static_cast<cocos2d::Sprite*>(InShadow.getParent());
	DepthLook& Depth{ GameContext::Get<DepthLook>() };
	const model::DepthLookSettings& Settings{ Depth.GetSettings() };
	const model::SceneLight& Light{ Settings.GetLight() };
	const float Squash{ Caster ? UpdateTilt(*Caster, InKind) : 1.0f };
	if (!Caster || (!Caster->getSpriteFrame() && InKind != model::EDepthCaster::Building) || !Depth.IsShadowEnabled() || Light.GetShadowOpacity() <= 0.0f)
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
	if (InKind == model::EDepthCaster::Building)
	{
		RefreshBuilding(InShadow, *Caster);
		return;
	}
	if (InShadow.getSpriteFrame() != Caster->getSpriteFrame())
	{
		InShadow.setSpriteFrame(Caster->getSpriteFrame());
	}
	const model::Color ShadowColor{ Light.GetShadowColor() };
	InShadow.setColor(cocos2d::Color3B(ShadowColor.R, ShadowColor.G, ShadowColor.B));
	InShadow.setOpacity(Layer ? FullOpacity : static_cast<GLubyte>(Light.GetShadowOpacity() * 255.0f));

	const float CasterScale{ std::max(Caster->getScaleX(), MinNodeScale) };
	const float AirTiles{ std::max(0.0f, CasterScale / InGroundScale - 1.0f) * AirTilesPerScale };
	model::Vec2f Fall{ Settings.GetSpriteShadow(Settings.GetHeights().GetCaster(InKind) + AirTiles) * TileSize };
	Fall = Fall + GetFlashPush(*Caster, Settings.GetHeights().GetCaster(InKind)) * Settings.GetLight().GetSpriteShadowLength();
	// A box caster is raised so that its lid sits on the face; the shadow is its child and would ride up with it, so it starts that much lower.
	const bool bBox{ Squash < 1.0f && (InKind == model::EDepthCaster::Crate || InKind == model::EDepthCaster::Base || InKind == model::EDepthCaster::Building) };
	const float Lowered{ bBox ? Caster->getContentSize().height * CasterScale * (1.0f - Squash) * 0.5f : 0.0f };
	const cocos2d::Vec2 Local{ ToCasterSpace(*Caster, cocos2d::Vec2(Fall.X, Fall.Y - Lowered), Squash, CasterScale) };
	const float ShadowScale{ Settings.GetHeights().GetShadowScale(InKind) * InGroundScale / CasterScale };
	const cocos2d::Size Content{ InShadow.getContentSize() };
	// The silhouette is stretched along the fall like a wall's shadow: its near end stays under the object, the far end reaches where the copy used to float.
	const model::ShadowShape Shape{ model::ShadowShape::Compute(model::Vec2f(Local.x, Local.y), model::Vec2f(Content.width * ShadowScale, Content.height * ShadowScale)) };
	InShadow.setPosition(cocos2d::Vec2(Caster->getContentSize().width * 0.5f, Caster->getContentSize().height * 0.5f) + cocos2d::Vec2(Shape.Offset.X, Shape.Offset.Y));
	InShadow.setScale(ShadowScale);
	if (Shape.Stretch > 1.0f)
	{
		const cocos2d::Mat4 Transform{ MakeStretch(Shape, Content) };
		InShadow.setAdditionalTransform(&Transform);
	}
	else
	{
		InShadow.setAdditionalTransform(nullptr);
	}
}

void GroundShadow::RefreshBuilding(cocos2d::Sprite& InShadow, cocos2d::Sprite& InCaster)
{
	DepthLook& Depth{ GameContext::Get<DepthLook>() };
	const model::DepthLookSettings& Settings{ Depth.GetSettings() };
	const model::SceneLight& Light{ Settings.GetLight() };
	const auto* const Box = dynamic_cast<ShareBox*>(InShadow.getUserObject());
	const float Share{ Box ? Box->Value : 1.0f };
	const bool bRuin{ Box && Box->bRuin };
	const cocos2d::Size Content{ InCaster.getContentSize() };
	// The ring of a fallen building: four strips along its sides.
	const float Thick{ Content.width * RuinRingShare };
	const cocos2d::Rect Strips[RuinStrips] = { cocos2d::Rect(0.0f, 0.0f, Content.width, Thick), cocos2d::Rect(0.0f, Content.height - Thick, Content.width, Thick),
		cocos2d::Rect(0.0f, 0.0f, Thick, Content.height), cocos2d::Rect(Content.width - Thick, 0.0f, Thick, Content.height) };
	if (cocos2d::Sprite* const Proxy = FindHeightProxy(InCaster))
	{
		const GLubyte Red{ static_cast<GLubyte>(Share * 255.0f) };
		const cocos2d::Rect Rect{ bRuin ? cocos2d::Rect(0.0f, 0.0f, 1.0f, 1.0f) : cocos2d::Rect(0.0f, 0.0f, Content.width, Content.height) };
		if (!Proxy->getTextureRect().equals(Rect))
		{
			Proxy->setTextureRect(Rect);
		}
		Proxy->setColor(cocos2d::Color3B(Red, Red, Red));
		Proxy->setOpacity(bRuin ? 0 : 255);
		for (int Index = 0; bRuin && Index < RuinStrips; ++Index)
		{
			auto* Strip{ static_cast<cocos2d::Sprite*>(Proxy->getChildByTag(Index + 1)) };
			if (!Strip)
			{
				Strip = cocos2d::Sprite::create();
				Strip->setAnchorPoint(cocos2d::Vec2::ZERO);
				Strip->setBlendFunc(cocos2d::BlendFunc::DISABLE);
				Proxy->addChild(Strip, 0, Index + 1);
			}
			Strip->setPosition(Strips[Index].origin);
			Strip->setTextureRect(cocos2d::Rect(0.0f, 0.0f, Strips[Index].size.width, Strips[Index].size.height));
			Strip->setColor(cocos2d::Color3B(Red, Red, Red));
		}
	}
	// The same fall a wall of that height has (the wall shadows' direction), in the caster's own space.
	const float FullHeight{ Settings.GetHeights().GetCaster(model::EDepthCaster::Building) };
	const model::Vec2f Fall{ Settings.GetScreenShadow(FullHeight * Share) * TileSize };
	const float CasterScale{ std::max(InCaster.getScaleX(), MinNodeScale) };
	const cocos2d::Vec2 Local{ ToCasterSpace(InCaster, cocos2d::Vec2(Fall.X, Fall.Y), 1.0f, CasterScale) };
	InShadow.setPosition(cocos2d::Vec2::ZERO);
	InShadow.setScale(1.0f);
	InShadow.setAdditionalTransform(nullptr);
	auto* Poly{ static_cast<cocos2d::DrawNode*>(InShadow.getChildByName(PolyName)) };
	if (!Poly)
	{
		Poly = cocos2d::DrawNode::create();
		Poly->setName(PolyName);
		InShadow.addChild(Poly);
	}
	const auto SweepOf = [&Local](const cocos2d::Rect& InRect)
	{
		std::vector<cocos2d::Vec2> Corners;
		for (const cocos2d::Vec2& Corner : { cocos2d::Vec2(InRect.getMinX(), InRect.getMinY()), cocos2d::Vec2(InRect.getMaxX(), InRect.getMinY()), cocos2d::Vec2(InRect.getMaxX(), InRect.getMaxY()), cocos2d::Vec2(InRect.getMinX(), InRect.getMaxY()) })
		{
			Corners.push_back(Corner);
			Corners.push_back(Corner + Local);
		}
		return HullOf(Corners);
	};
	const model::Color ShadowColor{ Light.GetShadowColor() };
	const bool bLayer{ ShadowLayer::GetCurrent() != nullptr };
	const float Alpha{ bLayer ? 1.0f : Light.GetShadowOpacity() };
	Poly->clear();
	const cocos2d::Color4F Fill(ShadowColor.R / 255.0f * Alpha, ShadowColor.G / 255.0f * Alpha, ShadowColor.B / 255.0f * Alpha, Alpha);
	for (int Index = 0; Index < (bRuin ? RuinStrips : 1); ++Index)
	{
		const std::vector<cocos2d::Vec2> Hull{ SweepOf(bRuin ? Strips[Index] : cocos2d::Rect(0.0f, 0.0f, Content.width, Content.height)) };
		if (Hull.size() >= 3)
		{
			Poly->drawSolidPoly(Hull.data(), static_cast<unsigned>(Hull.size()), Fill);
		}
	}
}

cocos2d::Mat4 GroundShadow::MakeStretch(const model::ShadowShape& InShape, const cocos2d::Size& InContent)
{
	const float Angle{ std::atan2(InShape.Axis.Y, InShape.Axis.X) };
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
	SpriteLight& Light{ GameContext::Get<SpriteLight>() };
	if (!Light.IsEnabled() || !InCaster.getParent())
	{
		return model::Vec2f(0.0f, 0.0f);
	}
	const cocos2d::Vec2 At{ InCaster.getParent()->convertToWorldSpace(InCaster.getPosition()) };
	return Light.GetFlashes().GetShadowPush(model::Vec2f(At.x, At.y)) * (InHeight * TileSize * FlashShadowTiles);
}

float GroundShadow::UpdateTilt(cocos2d::Sprite& InCaster, const model::EDepthCaster InKind)
{
	DepthLook& Depth{ GameContext::Get<DepthLook>() };
	const model::DepthLookSettings& Settings{ Depth.GetSettings() };
	cocos2d::Sprite* Side{ static_cast<cocos2d::Sprite*>(InCaster.getChildByName(SideName)) };
	if (!Depth.IsTiltEnabled() || !Settings.GetHeights().IsTilted(InKind) || !InCaster.getSpriteFrame())
	{
		InCaster.setAdditionalTransform(nullptr);
		if (Side)
		{
			Side->setVisible(false);
		}
		return 1.0f;
	}
	const float Squash{ Settings.GetCamera().GetSquash() };
	const bool bBox{ InKind == model::EDepthCaster::Crate || InKind == model::EDepthCaster::Base || InKind == model::EDepthCaster::Building };
	cocos2d::Mat4 Tilt{ TankTilt::MakeSquash(InCaster.getContentSize(), InCaster.getRotation(), Squash) };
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
	const float CasterScale{ std::max(InCaster.getScaleX(), MinNodeScale) };
	const float SideHeight{ Settings.GetCamera().GetSideHeight(Settings.GetHeights().GetCaster(InKind)) * TileSize };
	const cocos2d::Vec2 Center(InCaster.getContentSize().width * 0.5f, InCaster.getContentSize().height * 0.5f);
	Side->setPosition(Center + ToCasterSpace(InCaster, cocos2d::Vec2(0.0f, -SideHeight), Squash, CasterScale));
	return Squash;
}

} // namespace game::view::cocos
