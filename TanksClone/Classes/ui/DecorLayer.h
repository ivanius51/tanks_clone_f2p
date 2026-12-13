#pragma once

#include "cocos2d.h"

#include "model/render/DecorPlacement.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
/**
 * The placed decor sprites (stones, tufts, flowers, bricks, logs...) of one draw layer: the ones on open ground, or the ones at
 * the foot of walls that are drawn over the wall base. Frames come from the shared decor atlas and the tileset atlas; the
 * neutral ones take the tileset tint. It only draws: where things stand is decided by model::DecorPlacement.
 */
/** Which decor a layer builds: everything, the small ground decor, the solid big objects (drawn above the tanks) or the passable big ones (below them). */
enum class DecorPass
{
	All,
	Small,
	Big,
	Plants
};

class DecorLayer : public cocos2d::Node
{
public:
	/**
	 * The projected shadow frames are baked for the default light; InBakedFall is the screen shadow of one unit height for that light and InSunFall the same for the light of the scene: the
	 * frame is turned around its foot and stretched along the shadow only (a contact copy stays), so a moved or lowered sun needs no extra frames.
	 * Null when no sprite of the requested kind exists. `InRows` is the map height in tiles. */
	static DecorLayer* Create(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, int InRows, const cocos2d::Vec2& InShadowPerTile, float InShadowOpacity, const cocos2d::Vec2& InBakedFall = cocos2d::Vec2::ZERO, const cocos2d::Vec2& InSunFall = cocos2d::Vec2::ZERO, DecorPass InPass = DecorPass::All);

	/** Rebuilds the live shadows of the big objects for another sun (same units as InSunFall of Create). */
	void SetSunFall(const cocos2d::Vec2& InSunFall);

	/** Leans and squashes the plants of this layer away from the tanks over them (InTanks in the layer's coordinates). */
	void Bend(const TArray<cocos2d::Vec2>& InTanks, float InDeltaSeconds);

private:
	/** A big object whose shadow is projected live from its own silhouette (see model::DecorShadowShape). */
	struct LiveShadow
	{
		cocos2d::Node* Holder{ nullptr }; // the shadow nodes of this object, rebuilt when the sun moves
		model::DecorShadowShape Shape;
		std::string SoftFrame;	   // the soft silhouette (_ss), SoftPad larger on every side
		cocos2d::Size PictureSize; // the sprite picture, in points
		float Scale{ 1.0f };
		float Squash{ 1.0f }; // the sprite's own vertical squash
		cocos2d::Color3B Color;
		float Strength{ 1.0f };
	};

	/** A bush or grass that gives way to tanks; it bends about its foot. */
	struct Plant
	{
		cocos2d::Sprite* Sprite{ nullptr };
		float ScaleY{ 1.0f };
		float Lean{ 0.0f };	 // -1..1, the eased sideways push
		float Press{ 0.0f }; // 0..1, the eased squash
	};

	void BuildLive(const LiveShadow& InShadow) const;

	TArray<LiveShadow> LiveShadows;
	TArray<Plant> Plants;
	model::DecorBend BendLook;
	cocos2d::Vec2 BakedFall;
	cocos2d::Vec2 SunFall;

	void Build(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, int InRows, const cocos2d::Vec2& InShadowPerTile, float InShadowOpacity, const cocos2d::Vec2& InBakedFall, const cocos2d::Vec2& InSunFall, DecorPass InPass);
};
} // namespace game::view::cocos
