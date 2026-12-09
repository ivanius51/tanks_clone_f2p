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
class DecorLayer : public cocos2d::Node
{
public:
	/** Null when no sprite of the requested kind exists. `InRows` is the map height in tiles. */
	static DecorLayer* Create(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, int InRows, const cocos2d::Vec2& InShadowPerTile, float InShadowOpacity);

private:
	void Build(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, int InRows, const cocos2d::Vec2& InShadowPerTile, float InShadowOpacity);
};
} // namespace game::view::cocos
