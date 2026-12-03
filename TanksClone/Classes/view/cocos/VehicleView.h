#pragma once

#include <string_view>

#include "cocos2d.h"

namespace game::view::cocos
{
/** What a vehicle looks like beyond its hull sprite: the shield bubble and the shadow of the body. */
class VehicleView
{
public:
	void PlayShieldHit(cocos2d::Node* InNode);
	void SetShield(cocos2d::Node* InNode, bool bInOn);
	void UpdateBodyShadow(cocos2d::Node* InNode, const cocos2d::Vec2& InPosition);
	void RemoveBodyShadow();
	/** Swaps the turret sprite to the one of the weapon ("<texture>_turret_<weapon>"), or the default turret. */
	void ShowWeaponTurret(cocos2d::Node* InNode, std::string_view InTexturePath, std::string_view InWeaponId);
	/** Tilts the hull in the depth look (or restores it when the look is flat). */
	void UpdateTilt(cocos2d::Sprite& InHull) const;
	/** Where a muzzle point appears on screen after the tilt. */
	cocos2d::Vec2 TiltMuzzle(cocos2d::Sprite& InHull, const cocos2d::Vec2& InMuzzle) const;
	/** Lights the hull and its turret. */
	void UpdateLight(cocos2d::Sprite& InHull) const;

private:
	static void CopyShadowSilhouette(const cocos2d::Sprite& InHull, cocos2d::Sprite& OutShadow);

	cocos2d::Node* BodyShadowNode = nullptr;
};
} // namespace game::view::cocos
