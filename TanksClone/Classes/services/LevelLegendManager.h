#pragma once

#include "model/editor/LevelLegend.h"

namespace game
{
/** Loads the level legend (configs/levels/legend.json) at startup and hands it to the level loader, the scenes and the editor. */
class LevelLegendManager
{
public:
	void Init();

	const model::LevelLegend& Get() const { return Legend; }

private:
	model::LevelLegend Legend;
};
} // namespace game
