#pragma once

#include "cocos2d.h"

#include "model/tilemerge/ForestPlacement.h"
#include "model/tilemerge/TileMergeSettingsFwd.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
/**
 * Tree clump sprites stood along the south edge of the forest floor, above the tanks, so the seam between the baked forest and
 * the plain ground is hidden and a tank at the edge is partly behind the trees. It only places sprites: where is decided
 * by model::ForestPlacement.
 */
class ForestSpriteLayer : public cocos2d::Node
{
public:
	/** `InForest` and `InBlocked` (walls and other objects) are one byte per cell, InColumns x InRows from the top; null when nothing is drawn. */
	static ForestSpriteLayer* Create(const model::TileMergeSettings& InSettings, int InColumns, int InRows, const TArray<std::uint8_t>& InForest, const TArray<std::uint8_t>& InBlocked, unsigned InSeed);

private:
	void Build(const model::TileMergeSettings& InSettings, int InColumns, int InRows, const TArray<std::uint8_t>& InForest, const TArray<std::uint8_t>& InBlocked, unsigned InSeed);
};
} // namespace game::view::cocos
