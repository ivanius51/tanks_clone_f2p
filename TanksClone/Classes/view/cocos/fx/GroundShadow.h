#pragma once

#include "cocos2d.h"

#include "model/render/DepthHeights.h"
#include "model/render/ShadowShape.h"

namespace game::view::cocos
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
	/** The caster was resized to its configured size: its shadow takes the new scale as the ground scale (no-op without a shadow). */
	static void Rebase(cocos2d::Node& InCaster);
	/** The caster is going: its shadow stops following it and fades out where it lies. */
	static void Release(cocos2d::Node& InCaster);
	/** Stretches a sprite's content along the shadow's fall, about its centre. */
	static cocos2d::Mat4 MakeStretch(const model::ShadowShape& InShape, const cocos2d::Size& InContent);
	/** How the flashes of explosions and shots push the shadow of something InHeight tiles tall standing here. */
	static model::Vec2f GetFlashPush(const cocos2d::Node& InCaster, float InHeight);
	static cocos2d::Sprite* Find(const cocos2d::Node& InCaster);
	static constexpr const char* NodeName = "ground_shadow";

private:
	static void Refresh(cocos2d::Sprite& InShadow, model::DepthCaster InKind, float InGroundScale);
	/** Returns the squash applied to the caster (1 when not tilted). */
	static float UpdateTilt(cocos2d::Sprite& InCaster, model::DepthCaster InKind);
};
} // namespace game::view::cocos
