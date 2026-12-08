#pragma once

#include <string_view>

#include "cocos2d.h"

#include "model/render/EffectStyle.h"

namespace game::model
{
struct PointLightDef;
}

namespace game::view::cocos
{

namespace effects
{
void Explosion(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition, bool bInBig);

using EffectStyle = model::EffectStyle;

void Play(std::string_view InEffectId, cocos2d::Node* InParent, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection = cocos2d::Vec2::ZERO,
	const EffectStyle& InStyle = EffectStyle());

/** Lights the tanks, ground and walls around a point of InParent for a moment (the effect's "light" node). */
void AddFlash(const model::PointLightDef& InDef, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition);
void AddLightPool(const model::PointLightDef& InDef, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, float InRadius);

void SpawnFlash(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition);

void RepairPulse(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition);
} // namespace effects
} // namespace game::view::cocos
