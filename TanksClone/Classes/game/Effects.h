#pragma once

#include <string_view>

#include "cocos2d.h"

#include "templates/TStoredString.h"

namespace game
{
namespace model
{
struct PointLightDef;
}

namespace effects
{
void Explosion(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition, bool bInBig);

/** Per-use changes to an effect: size across and along the shot, playback speed, tint. */
struct EffectStyle
{
	float Width = 1.0f;
	float Length = 1.0f;
	float Speed = 1.0f;
	cocos2d::Color3B Tint = cocos2d::Color3B::WHITE;
	/** The effect to play instead of the tank's default muzzle effect; empty keeps the default. */
	FPersistentString Effect;
	float LightRadius = 1.0f;
	float LightIntensity = 1.0f;
	bool bLightColor = false;
	cocos2d::Color3B LightColor = cocos2d::Color3B::WHITE;
	/** Draws the bright flare sprite at the muzzle; off for effects that are not a shot (a mine placed). */
	bool bFlare = true;
	/** Effect played after the muzzle one, e.g. smoke left behind; empty plays none. */
	FPersistentString Smoke;
	/** Seconds before the effect starts; the smoke waits for the muzzle animation. */
	float Delay = 0.0f;
};

void Play(std::string_view InEffectId, cocos2d::Node* InParent, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection = cocos2d::Vec2::ZERO,
	const EffectStyle& InStyle = EffectStyle());

/** Lights the tanks, ground and walls around a point of InParent for a moment (the effect's "light" node). */
void AddFlash(const model::PointLightDef& InDef, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition);
void AddLightPool(const model::PointLightDef& InDef, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, float InRadius);

void SpawnFlash(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition);

void RepairPulse(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition);
} // namespace effects
} // namespace game
