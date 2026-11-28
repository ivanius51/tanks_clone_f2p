#pragma once

#include <string>

#include "cocos2d.h"

#include "model/DepthLookSettings.h"

namespace game
{

/** What the tilted tank adds to the shared camera ("tilt" in configs/views/tank_look.json): the side color and the turret shadow; the shadow share is of the sprite height. */
struct TankTiltSettings
{
	bool bEnabled = true;
	float TurretShadowShare = 0.04f;
	unsigned char TurretShadowOpacity = 110;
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
	void Update(cocos2d::Sprite& InHull, const model::DepthLookSettings& InDepth, float InTileSize) const;
	/** Takes the tilt off a hull: no squash, no wall, no turret shadow. */
	void Clear(cocos2d::Sprite& InHull) const;

private:
	void UpdateWall(cocos2d::Sprite& InHull, const cocos2d::Vec2& InWallOffset) const;
	void UpdateTurret(cocos2d::Sprite& InHull, const cocos2d::Vec2& InRaise, const cocos2d::Vec2& InShadowDrop) const;
	cocos2d::Sprite& EnsureWallPiece(cocos2d::Sprite& InHull, const std::string& InName) const;

	TankTiltSettings Settings;
};
} // namespace game
