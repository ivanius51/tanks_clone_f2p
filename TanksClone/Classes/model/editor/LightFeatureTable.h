#pragma once

#include <array>

#include "model/editor/LightFeatures.h"

namespace game::model
{
/** One switch of LightFeatures with its caption in the lighting editor. */
struct LightFeatureRow
{
	const char* Caption;
	bool LightFeatures::* Member;
};

inline constexpr std::array<LightFeatureRow, 6> LightFeatureRows{ {
	{ "highlight", &LightFeatures::bHighlight },
	{ "dark edge", &LightFeatures::bDarkEdge },
	{ "bump", &LightFeatures::bBump },
	{ "normal map", &LightFeatures::bNormalMap },
	{ "flashes", &LightFeatures::bFlashes },
	{ "tile normals", &LightFeatures::bTileNormals },
} };

inline constexpr const char* GetLitClassCaption(const LitClass InClass)
{
	switch (InClass)
	{
	case LitClass::Tank:
		return "tank";
	case LitClass::Wall:
		return "wall";
	case LitClass::Floor:
		return "floor";
	default:
		return "";
	}
}

inline bool GetLightFeature(const LightFeatures& InFeatures, const LightFeatureRow& InRow)
{
	return InFeatures.*InRow.Member;
}

inline void SetLightFeature(LightFeatures& OutFeatures, const LightFeatureRow& InRow, const bool bInValue)
{
	OutFeatures.*InRow.Member = bInValue;
}
} // namespace game::model
