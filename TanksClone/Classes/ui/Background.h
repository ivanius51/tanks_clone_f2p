#pragma once

#include <string>
#include <string_view>

#include "cocos2d.h"

#include "model/tilemerge/TileMergeSettings.h"
#include "templates/TContainers.h"

namespace game::model
{
class LevelLegend;
}

namespace game::view::cocos
{
cocos2d::Node* CreateBackground(unsigned InSeed, const std::string& InTileset, int InColumns, int InRows, const TArray<std::string>& InGround, const model::LevelLegend& InLegend, bool bInMergedFloor, std::string_view InCovered = {}, const model::TileMergeSettings::SplatLook* InSplat = nullptr);
} // namespace game::view::cocos
