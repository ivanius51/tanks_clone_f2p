#pragma once

#include <string_view>

#include "cocos2d.h"

#include "model/render/EffectStyle.h"

namespace game::model
{
class IConfigNode;
struct PointLightDef;
}

namespace game::view::cocos
{

namespace effects
{
void Explosion(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition, bool bInBig);
/**
 * A part of a destroyed tank has landed in its crater: it turns dark and charred (tinted toward the ground), sinks a little into the
 * bowl and lies there for InHoldSeconds, then fades out over a random 30-70 s like the crater.
 */
void SettleWreckPart(cocos2d::Sprite& InPart, float InHoldSeconds, bool bInBroken = false);
/** The burnt hull of a wreck: its outline torn and ragged (no rectangle), a few holes, charred. Keeps the sprite's tint animation. */
void TearWreckHull(cocos2d::Sprite& InHull);

using EffectStyle = model::EffectStyle;

void Play(std::string_view InEffectId, cocos2d::Node* InParent, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection = cocos2d::Vec2::ZERO,
	const EffectStyle& InStyle = EffectStyle());

/** Plays an effect as InDefinition describes it, whatever the config file says: the effects editor previews its edits. */
void PlayDefinition(const model::IConfigNode& InDefinition, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition,
	const cocos2d::Vec2& InShotDirection = cocos2d::Vec2::ZERO, const EffectStyle& InStyle = EffectStyle());

/** Lights the tanks, ground and walls around a point of InParent for a moment (the effect's "light" node). */
void AddFlash(const model::PointLightDef& InDef, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition);
void AddLightPool(const model::PointLightDef& InDef, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, float InRadius);

void SpawnFlash(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition);

void RepairPulse(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition);
} // namespace effects
} // namespace game::view::cocos
