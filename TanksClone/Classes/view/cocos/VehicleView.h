#pragma once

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

private:
	static void CopyShadowSilhouette(const cocos2d::Sprite& InHull, cocos2d::Sprite& OutShadow);

	cocos2d::Node* BodyShadowNode = nullptr;
};
} // namespace game::view::cocos
