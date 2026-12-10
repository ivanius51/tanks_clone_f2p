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
/** Which decor a layer builds: everything, the small ground decor, or the big objects (drawn above the tanks). */
enum class DecorPass
{
	All,
	Small,
	Big
};

class DecorLayer : public cocos2d::Node
{
public:
	/**
	 * The projected shadow frames are baked for the default light; InBakedFall is the screen shadow of one unit height for that light and InSunFall the same for the light of the scene: the
	 * frame is turned around its foot and stretched along the shadow only (a contact copy stays), so a moved or lowered sun needs no extra frames.
	 * Null when no sprite of the requested kind exists. `InRows` is the map height in tiles. */
	static DecorLayer* Create(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, int InRows, const cocos2d::Vec2& InShadowPerTile, float InShadowOpacity, const cocos2d::Vec2& InBakedFall = cocos2d::Vec2::ZERO, const cocos2d::Vec2& InSunFall = cocos2d::Vec2::ZERO, DecorPass InPass = DecorPass::All);

private:
	void Build(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, int InRows, const cocos2d::Vec2& InShadowPerTile, float InShadowOpacity, const cocos2d::Vec2& InBakedFall, const cocos2d::Vec2& InSunFall, DecorPass InPass);
};
} // namespace game::view::cocos
