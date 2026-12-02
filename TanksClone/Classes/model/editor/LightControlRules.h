#pragma once

#include "model/editor/LightFeatures.h"

namespace game::model
{
/** The controls of the lighting editor that can be greyed out. */
enum class LightControl
{
	Highlight,
	DarkEdge,
	Bump,
	RimPx,
	NormalMap,
	Flashes,
	TileNormals
};

/** InAllowed is the class profile already combined with the graphics quality: a control is active only while its term is on there. */
inline bool IsLightControlActive(const LightFeatures& InAllowed, const LitClass InClass, const LightControl InControl)
{
	switch (InControl)
	{
	case LightControl::Highlight:
	case LightControl::RimPx:
		return InAllowed.bHighlight;
	case LightControl::DarkEdge:
		return InAllowed.bDarkEdge;
	case LightControl::Bump:
		return InAllowed.bBump;
	case LightControl::NormalMap:
		return InAllowed.bNormalMap;
	case LightControl::Flashes:
		return InAllowed.bFlashes;
	case LightControl::TileNormals:
		return InClass == LitClass::Floor && InAllowed.bBump;
	default:
		return false;
	}
}
} // namespace game::model
