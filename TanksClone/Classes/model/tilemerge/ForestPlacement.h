#pragma once

#include <cstdint>

#include "templates/TContainers.h"

namespace game::model
{
/** One tree clump on the map: its base point in tiles (rows count from the top), which picture, and mirrored or not. */
struct ForestSprite
{
	float Column{ 0.0f };
	float Row{ 0.0f };
	int Variant{ 0 };
	bool bFlip{ false };
};

/**
 * Decides where tree clumps stand along the south edge of a forest, so they cover the seam between the forest floor and the
 * plain ground without climbing the map. A clump keeps away from walls and other objects (its crown reaches two cells up).
 * The same seed gives the same clumps; the map border is not an edge.
 */
class ForestPlacement
{
public:
	/**
	 * `InForest` holds one byte per cell (non-zero = forest), InColumns x InRows, row by row from the top; `InBlocked` is the
	 * same for cells with a wall or another object (empty = none).
	 */
	static TArray<ForestSprite> Place(int InColumns, int InRows, const TArray<std::uint8_t>& InForest, const TArray<std::uint8_t>& InBlocked, unsigned InSeed, int InVariantCount, float InDensity);
};
} // namespace game::model
