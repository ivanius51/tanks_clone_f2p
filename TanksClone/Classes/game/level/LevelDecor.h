#pragma once

#include <string>

#include "game/level/LevelLoader.h"
#include "model/render/DecorPlacement.h"
#include "templates/TContainers.h"

namespace game
{
/**
 * Where the tileset's decor stands on a level. The game builds blockers under the big objects from this and the view draws the
 * same list, so a headless run and the real game agree. The seed comes from the level alone (its own seed, else its layout), so
 * the decor of a level is the same in every run. Engine free.
 */
class LevelDecor
{
public:
	/** The seed of the level's decor. */
	static unsigned GetSeed(const LevelData& InLevel);
	/** Reads the tileset's decor settings and places the decor; false when the tileset has none. */
	static bool Place(const LevelData& InLevel, const std::string& InTileset, model::DecorSettings& OutSettings, TArray<model::DecorSprite>& OutPlaced);
};
} // namespace game
