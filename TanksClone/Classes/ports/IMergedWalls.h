#pragma once

#include "model/tilemerge/TileMergeSettingsFwd.h"

namespace game::model
{
struct Vec2f;
}

namespace game::ports
{
/** A drawing that joins neighbouring walls into one shape: walls tell it which of its cells they fill. */
class IMergedWalls
{
public:
	virtual ~IMergedWalls() = default;

	/** Cells along one side of a tile. */
	virtual int GetSubdivision() const = 0;
	virtual bool ToCell(const model::Vec2f& InPosition, int& OutColumn, int& OutRow) const = 0;
	virtual void SetCell(int InColumn, int InRow, model::EMergeMaterial InMaterial, float InAmount) = 0;
};
} // namespace game::ports
