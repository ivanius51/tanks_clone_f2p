#pragma once

#include <algorithm>
#include <string_view>

namespace game::model
{
/** How walls are shown: straight from above, tilted but inside their tiles, or tilted and standing above them. */
enum class EWallViewMode
{
	TopDown,
	InTile,
	Raised
};

inline EWallViewMode ParseWallViewMode(const std::string_view InName)
{
	return InName == "raised" ? EWallViewMode::Raised : (InName == "in_tile" ? EWallViewMode::InTile : EWallViewMode::TopDown);
}

/** The tilted camera as a wall sees it: the screen height of its front, and how much its top and front are shortened. */
struct WallProjection
{
	float FacePx{ 24.0f };
	float TopSquash{ 1.0f };
	float FrontSquash{ 1.0f };

	/** What the front and the shortened top of one tile need beyond that tile. */
	float GetRisePx(const float InTilePx) const { return std::clamp(FacePx + (TopSquash - 1.0f) * InTilePx, 0.0f, InTilePx); }
};
} // namespace game::model
