#pragma once

#include "model/tilemerge/WallProjection.h"
#include "model/render/DisplayTypes.h"

namespace game
{
/** The look of the game, chosen in the settings: pixel art, classic or a 3D look. */
enum class EArtStyle
{
	PixelArt,
	Classic,
	Look3D,
};
constexpr int ArtStyleCount{ 3 };

/** What an art style switches on ("art_styles" in configs/platform/display.json). */
struct ArtStyleDef
{
	ETextureQuality Textures{ ETextureQuality::Hd };
	bool bSmooth{ true };
	bool bWallMerge{ true };
	bool bTilt{ false };
	bool bShadows{ false };
	/** The tanks alone get a contact shadow and a cast shadow (the look without the full shadow pass). */
	bool bTankShadow{ false };
	/** Ruts left by a tank turning on the spot. */
	bool bTurnRuts{ true };
	model::EWallViewMode WallView{ model::EWallViewMode::TopDown };
};

/** The definition of a profile art style; an out of range value is clamped. */
const ArtStyleDef& GetArtStyleDef(int InStyle);
/** The style the profile has chosen. */
const ArtStyleDef& GetActiveArtStyle();
} // namespace game
