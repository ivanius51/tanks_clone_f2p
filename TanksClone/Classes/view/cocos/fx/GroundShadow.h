#pragma once

#include "cocos2d.h"

#include "model/render/DepthHeights.h"

namespace game::model
{
struct ShadowShape;
}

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
	/** The kind a caster's shadow was attached with; false when it has none. */
	static bool GetKind(const cocos2d::Node& InCaster, model::DepthCaster& OutKind);
	/** A building's standing height as a share of its full height (0..1): a worn building throws a shorter shadow. */
	static void SetBuildingShare(cocos2d::Node& InCaster, float InShare);
	/**
	 * The building fell: where it stood a low ring of broken wall is left, throwing its own short shadow across the open
	 * floor inside and out, until InSeconds are over. The block's own shadow is released separately.
	 */
	static void LeaveRuin(cocos2d::Node& InBlock, float InSeconds);
	/** A solid stand-in for a building, hidden in the main pass: the height pass draws it with its height share in red. */
	static cocos2d::Sprite* FindHeightProxy(const cocos2d::Node& InCaster);
	static constexpr const char* NodeName = "ground_shadow";
	static constexpr const char* HeightProxyName = "ground_shadow_height";

private:
	static void Refresh(cocos2d::Sprite& InShadow, model::DepthCaster InKind, float InGroundScale);
	/** A building's shadow is the sweep of its footprint along the fall of its height, like a wall's, drawn as one polygon. */
	static void RefreshBuilding(cocos2d::Sprite& InShadow, cocos2d::Sprite& InCaster);
	/** Returns the squash applied to the caster (1 when not tilted). */
	static float UpdateTilt(cocos2d::Sprite& InCaster, model::DepthCaster InKind);
};
} // namespace game::view::cocos
