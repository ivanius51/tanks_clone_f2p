#pragma once

#include <string>

#include "cocos2d.h"

#include "model/render/DepthLookSettings.h"

namespace game::view::cocos
{

/** What the tilted tank adds to the shared camera and light ("tilt" in configs/looks/tank_look.json): the color of the hull side. */
struct TankTiltSettings
{
	bool bEnabled{ true };
	cocos2d::Color3B WallColor{ 30, 32, 30 };

	static TankTiltSettings Load();
};

/**
 * Makes a top-down tank look slightly tilted without new art: the whole tank is squashed along the screen's vertical axis
 * (whatever its heading), a dark wall shows under the hull and tracks, and the turret sits raised over a shadow.
 * The squash, the side and the turret lift come from the shared camera and the hull and turret heights (DepthLook).
 */
class TankTilt
{
public:
	explicit TankTilt(const TankTiltSettings& InSettings);
	void Update(cocos2d::Sprite& InHull, const model::DepthLookSettings& InDepth, float InTileSize, const model::Vec2f& InBodyOffsetTiles = model::Vec2f(0.0f, 0.0f)) const;
	/** Takes the tilt off a hull: no squash, no wall, no turret shadow. */
	void Clear(cocos2d::Sprite& InHull) const;
	/** The screen-vertical squash of a node of this size turned by InRotation, in the node's own space. */
	static cocos2d::Mat4 MakeSquash(const cocos2d::Size& InSize, float InRotation, float InSquash);
	/** Where a point given in the hull's parent space (a muzzle) lands on screen once the squash and the turret lift are drawn. */
	cocos2d::Vec2 ScreenMuzzle(const cocos2d::Sprite& InHull, const cocos2d::Vec2& InMuzzle, const model::DepthLookSettings& InDepth, float InTileSize) const;

private:
	void UpdateWall(cocos2d::Sprite& InHull, const cocos2d::Vec2& InWallOffset) const;
	void UpdateTurret(cocos2d::Sprite& InHull, const cocos2d::Vec2& InRaise, const cocos2d::Vec2& InShadowDrop, const model::SceneLight& InLight) const;
	void UpdateTurretSide(cocos2d::Sprite& InHull, const cocos2d::Vec2& InRaise, const cocos2d::Vec2& InDown) const;
	cocos2d::Sprite& EnsureWallPiece(cocos2d::Sprite& InHull, const std::string& InName) const;

	TankTiltSettings Settings;
};
} // namespace game::view::cocos
