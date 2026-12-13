#include "view/cocos/fx/TankTilt.h"

#include <algorithm>

#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "services/ConfigRefs.h"

namespace game::view::cocos
{

namespace
{
	const char* const WallPrefix = "tilt_wall_";
	const char* const TurretName = "turret";
	const char* const TurretShadowName = "tilt_turret_shadow";
	const char* const HullPieceName = "hull";
	const char* const TrackNames[] = { "track_left", "track_right" };
	constexpr int WallZ{ -2 };
	constexpr int TurretShadowZ{ 9 };
	constexpr int TurretSideSteps{ 2 };
	const char* const TurretSidePrefix = "tilt_turret_side_";
	constexpr float DegreesToRadians{ 3.14159265358979f / 180.0f };
	constexpr float MinNodeScale{ 0.01f };

	cocos2d::Color3B ReadColor(const model::IConfigNode& InNode)
	{
		return cocos2d::Color3B(static_cast<GLubyte>(InNode.GetItem(0)->ReadNumber().value_or(0.0)), static_cast<GLubyte>(InNode.GetItem(1)->ReadNumber().value_or(0.0)), static_cast<GLubyte>(InNode.GetItem(2)->ReadNumber().value_or(0.0)));
	}

	// Turns a screen-space vector into the coordinates of a node turned by InNodeRotation (cocos turns clockwise).
	cocos2d::Vec2 ToLocal(const cocos2d::Vec2& InScreen, const float InNodeRotation)
	{
		return InScreen.rotateByAngle(cocos2d::Vec2::ZERO, InNodeRotation * DegreesToRadians);
	}

}

TankTiltSettings TankTiltSettings::Load()
{
	TankTiltSettings Result;
	const model::IConfigNode* const Node = config_refs::GetConfig(ids::configs::TankLook).FindChild("tilt");
	if (!Node)
	{
		return Result;
	}
	Result.bEnabled = Node->GetValueOr("enabled", Result.bEnabled);
	if (const model::IConfigNode* const Color = Node->FindChild("wall_color"))
	{
		Result.WallColor = ReadColor(*Color);
	}
	return Result;
}

TankTilt::TankTilt(const TankTiltSettings& InSettings)
	: Settings(InSettings)
{
}

cocos2d::Mat4 TankTilt::MakeSquash(const cocos2d::Size& InSize, const float InRotation, const float InSquash)
{
	const float Angle{ -InRotation * DegreesToRadians };
	// A squash along the screen's vertical axis is done in the node's own space: turn back, squash, turn forward.
	cocos2d::Mat4 Back;
	cocos2d::Mat4::createRotationZ(-Angle, &Back);
	cocos2d::Mat4 Scale;
	cocos2d::Mat4::createScale(1.0f, InSquash, 1.0f, &Scale);
	cocos2d::Mat4 Forward;
	cocos2d::Mat4::createRotationZ(Angle, &Forward);
	cocos2d::Mat4 ToCenter;
	cocos2d::Mat4::createTranslation(InSize.width * 0.5f, InSize.height * 0.5f, 0.0f, &ToCenter);
	cocos2d::Mat4 FromCenter;
	cocos2d::Mat4::createTranslation(-InSize.width * 0.5f, -InSize.height * 0.5f, 0.0f, &FromCenter);
	return ToCenter * Back * Scale * Forward * FromCenter;
}

void TankTilt::Update(cocos2d::Sprite& InHull, const model::DepthLookSettings& InDepth, const float InTileSize, const model::Vec2f& InBodyOffsetTiles) const
{
	if (!Settings.bEnabled)
	{
		return;
	}
	const float Rotation{ InHull.getRotation() };
	const model::ViewCamera& Camera{ InDepth.GetCamera() };
	const float Squash{ Camera.GetSquash() };
	const cocos2d::Mat4 SquashTransform{ MakeSquash(InHull.getContentSize(), Rotation, Squash) };
	// The squash shortens the offsets too, so they are lengthened to land as many screen pixels as the camera says.
	const float LocalPerTile{ InTileSize / std::max(InHull.getScaleY(), MinNodeScale) };
	const auto ToHullSpace = [LocalPerTile, Squash, Rotation](const model::Vec2f& InScreenTiles)
	{
		return ToLocal(cocos2d::Vec2(InScreenTiles.X * LocalPerTile, InScreenTiles.Y * LocalPerTile / Squash), Rotation);
	};
	// The body's recoil and lean move everything drawn, in screen directions whatever the heading.
	const cocos2d::Vec2 Shift{ ToHullSpace(InBodyOffsetTiles) };
	cocos2d::Mat4 ShiftTransform;
	cocos2d::Mat4::createTranslation(Shift.x, Shift.y, 0.0f, &ShiftTransform);
	const cocos2d::Mat4 BodyTransform{ SquashTransform * ShiftTransform };
	InHull.setAdditionalTransform(&BodyTransform);
	const model::DepthHeights& Heights{ InDepth.GetHeights() };
	UpdateWall(InHull, ToHullSpace(model::Vec2f(0.0f, -Camera.GetSideHeight(Heights.GetCaster(model::EDepthCaster::Hull)))));
	// The turret's height above the hull is vertical in the world, so it shows as the same screen lift in every facing;
	// its shadow is the drawn turret moved away from the light, so it stays attached instead of under the unlifted base.
	const float TurretHeight{ Heights.GetCaster(model::EDepthCaster::Turret) };
	const model::Vec2f Raise(0.0f, Camera.GetLift(TurretHeight));
	UpdateTurret(InHull, ToHullSpace(Raise), ToHullSpace(Raise + InDepth.GetSpriteShadow(TurretHeight)), InDepth.GetLight());
	UpdateTurretSide(InHull, ToHullSpace(Raise), ToHullSpace(model::Vec2f(0.0f, -Camera.GetSideHeight(TurretHeight))));
}

cocos2d::Vec2 TankTilt::ScreenMuzzle(const cocos2d::Sprite& InHull, const cocos2d::Vec2& InMuzzle, const model::DepthLookSettings& InDepth, const float InTileSize) const
{
	if (!Settings.bEnabled)
	{
		return InMuzzle;
	}
	const model::ViewCamera& Camera{ InDepth.GetCamera() };
	const cocos2d::Vec2 Center{ InHull.getPosition() };
	const cocos2d::Vec2 Offset{ InMuzzle - Center };
	// The squash shortens the offset along the screen's vertical axis only; the turret lift moves it up by the same raise as the turret.
	const float TurretLift{ Camera.GetLift(InDepth.GetHeights().GetCaster(model::EDepthCaster::Turret)) * InTileSize };
	return Center + cocos2d::Vec2(Offset.x, Offset.y * Camera.GetSquash() + TurretLift);
}

void TankTilt::Clear(cocos2d::Sprite& InHull) const
{
	InHull.setAdditionalTransform(nullptr);
	if (cocos2d::Node* const Turret = InHull.getChildByName(TurretName))
	{
		Turret->setAdditionalTransform(nullptr);
	}
	InHull.removeChildByName(TurretShadowName);
	for (int Step = 1; Step <= TurretSideSteps; ++Step)
	{
		InHull.removeChildByName(TurretSidePrefix + std::to_string(Step));
	}
	InHull.removeChildByName(std::string(WallPrefix) + HullPieceName);
	for (const char* const TrackName : TrackNames)
	{
		InHull.removeChildByName(std::string(WallPrefix) + TrackName);
	}
}

cocos2d::Sprite& TankTilt::EnsureWallPiece(cocos2d::Sprite& InHull, const std::string& InName) const
{
	const std::string Name{ WallPrefix + InName };
	if (cocos2d::Sprite* const Existing = static_cast<cocos2d::Sprite*>(InHull.getChildByName(Name)))
	{
		return *Existing;
	}
	cocos2d::Sprite* const Piece = cocos2d::Sprite::create();
	Piece->setName(Name);
	Piece->setAnchorPoint(cocos2d::Vec2::ZERO);
	Piece->setColor(Settings.WallColor);
	InHull.addChild(Piece, WallZ);
	return *Piece;
}

void TankTilt::UpdateWall(cocos2d::Sprite& InHull, const cocos2d::Vec2& InWallOffset) const
{
	cocos2d::Sprite& Hull{ EnsureWallPiece(InHull, HullPieceName) };
	Hull.setSpriteFrame(InHull.getSpriteFrame());
	Hull.setPosition(InWallOffset);
	for (const char* const TrackName : TrackNames)
	{
		cocos2d::Sprite* const Track = static_cast<cocos2d::Sprite*>(InHull.getChildByName(TrackName));
		if (!Track)
		{
			continue;
		}
		cocos2d::Sprite& Piece{ EnsureWallPiece(InHull, TrackName) };
		Piece.setSpriteFrame(Track->getSpriteFrame());
		Piece.setPosition(Track->getPosition() + InWallOffset);
	}
}

void TankTilt::UpdateTurret(cocos2d::Sprite& InHull, const cocos2d::Vec2& InRaise, const cocos2d::Vec2& InShadowDrop, const model::SceneLight& InLight) const
{
	cocos2d::Sprite* const Turret = static_cast<cocos2d::Sprite*>(InHull.getChildByName(TurretName));
	if (!Turret)
	{
		return;
	}
	cocos2d::Mat4 Lift;
	cocos2d::Mat4::createTranslation(InRaise.x, InRaise.y, 0.0f, &Lift);
	Turret->setAdditionalTransform(&Lift);

	cocos2d::Sprite* Shadow{ static_cast<cocos2d::Sprite*>(InHull.getChildByName(TurretShadowName)) };
	if (!Shadow)
	{
		Shadow = cocos2d::Sprite::create();
		Shadow->setName(TurretShadowName);
		Shadow->setAnchorPoint(cocos2d::Vec2::ZERO);
		InHull.addChild(Shadow, TurretShadowZ);
	}
	const model::Color ShadowColor{ InLight.GetShadowColor() };
	Shadow->setColor(cocos2d::Color3B(ShadowColor.R, ShadowColor.G, ShadowColor.B));
	Shadow->setOpacity(static_cast<GLubyte>(InLight.GetShadowOpacity() * 255.0f));
	Shadow->setSpriteFrame(Turret->getSpriteFrame());
	Shadow->setRotation(Turret->getRotation());
	Shadow->setPosition(Turret->getPosition() + InShadowDrop);
}

void TankTilt::UpdateTurretSide(cocos2d::Sprite& InHull, const cocos2d::Vec2& InRaise, const cocos2d::Vec2& InDown) const
{
	const cocos2d::Sprite* const Turret = static_cast<const cocos2d::Sprite*>(InHull.getChildByName(TurretName));
	if (!Turret)
	{
		return;
	}
	for (int Step = 1; Step <= TurretSideSteps; ++Step)
	{
		const std::string Name{ TurretSidePrefix + std::to_string(Step) };
		cocos2d::Sprite* Side{ static_cast<cocos2d::Sprite*>(InHull.getChildByName(Name)) };
		if (!Side)
		{
			Side = cocos2d::Sprite::create();
			Side->setName(Name);
			Side->setAnchorPoint(cocos2d::Vec2::ZERO);
			Side->setColor(Settings.WallColor);
			// above the turret's shadow and under the turret itself
			InHull.addChild(Side, TurretShadowZ);
		}
		Side->setSpriteFrame(Turret->getSpriteFrame());
		Side->setRotation(Turret->getRotation());
		Side->setPosition(Turret->getPosition() + InRaise + InDown * (static_cast<float>(Step) / TurretSideSteps));
	}
}

} // namespace game::view::cocos
