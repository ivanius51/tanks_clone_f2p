#pragma once

#include <string_view>

#include "cocos2d.h"

#include "model/render/HullMotion.h"

namespace game::model
{
class TankColorSettings;
struct TankSlotColors;
}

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
	void UpdateContactShadow(const cocos2d::Sprite& InHull, const cocos2d::Vec2& InPosition);
	/** Swaps the turret sprite to the one of the weapon ("<texture>_turret_<weapon>"), or the default turret. */
	void ShowWeaponTurret(cocos2d::Node* InNode, std::string_view InTexturePath, std::string_view InWeaponId);
	/** Tilts the hull in the depth look (or restores it when the look is flat). */
	void UpdateTilt(cocos2d::Sprite& InHull);
	/** A shot along InShotDirection: the tilted body jerks back. */
	void Kick(const model::Vec2f& InShotDirection);
	/** Where a muzzle point appears on screen after the tilt. */
	cocos2d::Vec2 TiltMuzzle(cocos2d::Sprite& InHull, const cocos2d::Vec2& InMuzzle) const;
	/** Lights the hull and its turret, painted in the colours of the player slot. */
	void UpdateLight(cocos2d::Sprite& InHull, int InColorSlot, const model::TankSlotColors* InColors) const;

private:
	/** Copies of the silhouette from the shadow towards InReach (its own space). */
	static void SweepShadow(const cocos2d::Sprite& InHull, cocos2d::Sprite& OutShadow, const cocos2d::Vec2& InReach);
	static void CopyShadowSilhouette(const cocos2d::Sprite& InHull, cocos2d::Sprite& OutShadow);

	static const model::HullMotionSettings& LoadMotion();
	static const model::TankColorSettings& LoadColors();
	/** How far the body is drawn off its place this frame, in tiles. */
	model::Vec2f UpdateMotion(const cocos2d::Vec2& InPosition);

	cocos2d::Node* BodyShadowNode{ nullptr };
	/** The dark ellipse right under the hull, where it meets the ground. */
	cocos2d::Node* ContactShadowNode{ nullptr };
	model::HullMotion Motion{ LoadMotion() };
	cocos2d::Vec2 LastPosition;
	double LastTime{ -1.0 };
};
} // namespace game::view::cocos
