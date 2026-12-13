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
	void SettleWreckPart(cocos2d::Sprite& InPart, float InHoldSeconds, bool bInPiece = false, float InBrightness = 1.0f);

	/** How a hull breaks into pieces: a grid cut out of the source sprite's frame, each cell flies outward and settles charred. */
	struct HullPieces
	{
		int Grid{ 3 };
		int Count{ 8 };
		/** How far the pieces fly, in pixels, and for how long. */
		float Distance{ 0.0f };
		float Seconds{ 0.6f };
		float HoldSeconds{ 25.0f };
		/** The tint while flying. */
		cocos2d::Color3B Tint{ cocos2d::Color3B::WHITE };
		/** How light the pieces lie once settled: 1 is the charred wreck, below it is darker. */
		float Brightness{ 1.0f };
	};

	/** Breaks the sprite's frame into pieces that fly out and settle; the source itself is left as it is. */
	void ThrowHullPieces(cocos2d::Sprite& InSource, const HullPieces& InPieces);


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
