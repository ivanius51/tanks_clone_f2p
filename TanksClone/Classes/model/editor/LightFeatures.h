#pragma once

#include "model/base/ConfigNode.h"

namespace game::model
{
/** The kinds of object the light is applied to; each has its own profile (configs/looks/depth_look.json, "lit_classes"). */
enum class LitClass
{
	Tank,
	Wall,
	Floor,
	Count
};

inline constexpr int LitClassCount = static_cast<int>(LitClass::Count);

/**
 * Which lighting terms an object class takes: the rim highlight, the dark edge, the bump from brightness, the normal
 * map and the point-light flashes. The sliders set how strong a term is; a profile only says whether it applies.
 * The graphics quality has its own set of the same switches; a term is on only when both allow it.
 */
struct LightFeatures
{
	bool bHighlight{ true };
	bool bDarkEdge{ true };
	bool bBump{ true };
	bool bNormalMap{ true };
	bool bFlashes{ true };
	/** Repeating tiles: the seamless normal map is used for the bump even where normal_map is off. */
	bool bTileNormals{ true };
	/** How strong this class takes each term compared with the scene light's value (1 = as set in the light). */
	float HighlightScale{ 1.0f };
	float DarkEdgeScale{ 1.0f };
	float BumpScale{ 1.0f };

	float Highlight(const float InSceneValue) const { return bHighlight ? InSceneValue * HighlightScale : 0.0f; }
	float DarkEdge(const float InSceneValue) const { return bDarkEdge ? InSceneValue * DarkEdgeScale : 0.0f; }
	float Bump(const float InSceneValue) const { return bBump ? InSceneValue * BumpScale : 0.0f; }

	void Load(const IConfigNode& InNode)
	{
		bHighlight = InNode.GetValueOr("highlight", bHighlight);
		bDarkEdge = InNode.GetValueOr("dark_edge", bDarkEdge);
		bBump = InNode.GetValueOr("bump", bBump);
		bNormalMap = InNode.GetValueOr("normal_map", bNormalMap);
		bFlashes = InNode.GetValueOr("flashes", bFlashes);
		bTileNormals = InNode.GetValueOr("tile_normals", bTileNormals);
		HighlightScale = InNode.GetValueOr("highlight_scale", HighlightScale);
		DarkEdgeScale = InNode.GetValueOr("dark_edge_scale", DarkEdgeScale);
		BumpScale = InNode.GetValueOr("bump_scale", BumpScale);
	}

	LightFeatures operator&(const LightFeatures& InOther) const
	{
		return { bHighlight && InOther.bHighlight, bDarkEdge && InOther.bDarkEdge, bBump && InOther.bBump, bNormalMap && InOther.bNormalMap, bFlashes && InOther.bFlashes, bTileNormals && InOther.bTileNormals, HighlightScale * InOther.HighlightScale, DarkEdgeScale * InOther.DarkEdgeScale, BumpScale * InOther.BumpScale };
	}
};
} // namespace game::model
