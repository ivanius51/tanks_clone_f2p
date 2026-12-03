#pragma once

#include "cocos2d.h"

#include "model/render/DepthHeights.h"

namespace game
{

/**
 * The ground shadow of a small caster (bullet, bonus, wreck, flying turret, base): a dark copy of the caster's
 * sprite, under it, moved away from the shared light (DepthLook) by the caster's height. Growing past its
 * starting scale reads as rising into the air, so the shadow falls further and keeps its ground size. Casters marked "tilt"
 * in depth_look.json are also drawn like the tilted tanks: squashed by the camera, with a dark side below.
 */
class GroundShadow
{
public:
	static void Attach(cocos2d::Sprite& InCaster, model::DepthCaster InKind);
	static cocos2d::Sprite* Find(const cocos2d::Node& InCaster);
	static constexpr const char* NodeName = "ground_shadow";
	/** A sprite shadow falls this share of the light's full length: a low sun would cut it loose from its caster. */
	static constexpr float LengthShare = 0.5f;

private:
	static void Refresh(cocos2d::Sprite& InShadow, model::DepthCaster InKind, float InGroundScale);
	/** Returns the squash applied to the caster (1 when not tilted). */
	static float UpdateTilt(cocos2d::Sprite& InCaster, model::DepthCaster InKind);
};
} // namespace game
