#pragma once

#include <string_view>

#include "model/base/MathTypes.h"
#include "templates/TContainers.h"

namespace game::model
{
class IConfigNode;
}

namespace game::model
{
/** The color the world is multiplied by (ground tint, night, snow-blue), one per tileset, read from the "grade" node of depth_look.json. */
class WorldGrade
{
public:
	void Load(const IConfigNode& InNode);

	/** The tileset's own color, or the default one when it has none. */
	Color GetColor(std::string_view InTileset) const;
	Color GetDefaultColor() const { return DefaultColor; }

	/** Each channel of InBase scaled by the matching channel of InGrade. */
	static Color Multiply(const Color& InBase, const Color& InGrade);
	static bool IsNeutral(const Color& InColor);

private:
	Color DefaultColor{ 255, 255, 255 };
	TMap<FPersistentString, Color> Tilesets;
};
} // namespace game::model
