#pragma once

#include <cstdint>

#include "cocos2d.h"

#include "model/tilemerge/TileMergeSettingsFwd.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
/**
 * The forest of the quality levels without tile merging: every forest cell is a square cut out of the same seasonal
 * textures the merged forest uses, so it needs no shader. One layer lies on the floor, the other above the tanks.
 */
class ForestTileLayer
{
public:
	/** `InForest` is one byte per cell, InColumns x InRows from the top. Null when the settings name no texture. */
	static cocos2d::Node* CreateGround(const model::TileMergeSettings& InSettings, int InColumns, int InRows, const TArray<std::uint8_t>& InForest);
	/** The water, dirt or road cells of a tileset with ground art; InMaterial picks the slot of the atlas. */
	static cocos2d::Node* CreatePictured(const model::TileMergeSettings& InSettings, model::EMergeMaterial InMaterial, int InColumns, int InRows, const TArray<std::uint8_t>& InCells);
	static cocos2d::Node* CreateCanopy(const model::TileMergeSettings& InSettings, int InColumns, int InRows, const TArray<std::uint8_t>& InForest);
};
} // namespace game::view::cocos
