#pragma once

#include <cstdint>
#include <string>

#include "model/base/ConfigNode.h"
#include "templates/TContainers.h"

namespace game::model
{
/** Where a decor sprite belongs: scattered on open ground, at the foot of a wall (drawn over its base), or a big object. */
enum class DecorGroup
{
	Ground,
	Feet,
	Big,
	Patch, // a big soft decal (dirt, trampled grass) laid across tile borders
	Prep   // soft ground prepared under a cluster or a big object (darker lush turf, bare soil); never picked on its own
};

/** Where a big object stands in its own picture (measured by decor_atlas.py), so its shadow can be projected live from the current sun. Shares of the picture: x from the left, y from the bottom. */
enum class DecorShadowKind
{
	None,
	Stand, // bush, fern: the silhouette flipped down from its ground line and leaned along the light
	Tuft,  // thin grass: the same, the ground line at its foot
	Stone, // a solid lump: its silhouette dragged along the light, longer for a tall one
	Lying  // log, twigs: its silhouette dragged a little along the light
};

struct DecorShadowShape
{
	DecorShadowKind Kind{ DecorShadowKind::None };
	float X{ 0.5f };	  // the weight centre
	float Ground{ 0.0f }; // the ground line the silhouette flips about (raised toward the weight centre)
	float Foot{ 0.0f };	  // the lowest edge right under the centre: the contact oval sits here
	float Width{ 1.0f };  // the opaque width
	float Flat{ 1.0f };	  // < 1 for a low wide object: what shows is mostly its top, the shadow is shorter
	float Tall{ 1.0f };	  // a standing stone throws a longer shadow than a flat one
	float Thick{ 0.0f };  // twice the deepest inside distance, in widths
	float Reach{ 0.05f }; // the stone shadow step, in widths
};

/** A square of a solid decor object's footprint: its centre from the picture's centre (x right, y up) and its side, in picture widths. */
struct DecorBlock
{
	float X{ 0.0f };
	float Y{ 0.0f };
	float Size{ 0.0f };
};

/** One square of a placed object's footprint in tiles: its centre (rows count from the top) and its side. */
struct DecorFootprint
{
	float Column{ 0.0f };
	float Row{ 0.0f };
	float Size{ 0.0f };
};

/** One kind of decor sprite: the frame, how often it is picked, how wide it is drawn and how it may be turned. */
struct DecorItemDef
{
	std::string Frame;
	DecorGroup Group{ DecorGroup::Ground };
	float Weight{ 1.0f };
	float SizeTiles{ 0.3f };
	bool bUpright{ false };					// stands (mushrooms, grass): mirrored and slightly leaned, never turned over
	std::string Prep;						// frame of the Prep item laid under the group this item belongs to
	int PrepItem{ -1 };						// index of that Prep item (resolved on load)
	float CastSquash{ 0.0f };				// > 0: this object's own cast-shadow squash (a diagonal log), else the tileset's
	float CastShift{ 0.0f };				// sideways shift of its cast shadow, in widths
	float CastRotation{ 0.0f };				// turns its cast shadow counterclockwise about the foot, degrees
	float CastLift{ 0.0f };					// raises its cast shadow into the object, as a share of the height
	float CastScale{ 1.0f };				// its cast shadow opacity, times the tileset's
	float ContactScale{ 1.0f };				// its contact shadow opacity, times the tileset's
	float ContactWidth{ 1.04f };			// width of its contact shadow, in widths of the object
	std::string Name;						// readable name for tools and sheets (log, branch pile ...)
	float ContactSquash{ 1.0f };			// taller contact shadow for shapes that lie diagonally or have gaps (logs, piles)
	float ContactLift{ 0.0f };				// raises it into the object, as a share of its height
	float Bed{ 0.0f };						// opacity of a wide, very soft dark bed right under the foot (airy piles of twigs)
	float Sink{ 0.0f };						// how far the object sinks into the ground, as a share of its height
	std::uint8_t ShadowColor[3]{ 0, 0, 0 }; // own shadow colour when bShadowColor
	bool bShadowColor{ false };
	bool bCompanion{ false }; // only stands next to other objects (flowers), never as the anchor of a group
	float Lift{ 0.0f };		  // raises the head above its Under frame, in tiles: a flower stands up on its stalk
	std::string Under;		  // a frame drawn first at the same spot (the grass a flower head grows from)
	bool bTinted{ true };	  // takes the tileset tint (the neutral sprites of the shared atlas)
	DecorShadowShape Shadow;  // where it stands, for the live shadow (big objects)
	TArray<DecorBlock> Blocks; // its collision preset; none: tanks and shots pass it
};

/** How decor objects are grounded (background.json, "grounding" of a tileset): a squashed, bottom-anchored sprite with a contact and a cast shadow cut from its own silhouette. */
struct DecorGrounding
{
	float Squash{ 0.8f };						 // vertical squash of big objects (their foot is the anchor)
	float Contact{ 0.45f };						 // opacity of the tight shadow hugging the foot
	float ContactHeight{ 0.2f };				 // its height as a share of the object's height
	float Cast{ 0.23f };						 // opacity of the shadow leaning down-right
	float CastSquash{ 0.5f };					 // its vertical squash
	float CastSkew{ 18.0f };					 // its lean, degrees (toward the lower right, like the walls' shadows)
	float PatchOpacity{ 0.67f };				 // the ground patches (smudges of the tileset): how strong they show
	std::uint8_t PatchColor[3]{ 255, 255, 255 }; // multiplies the patch picture (snow: a cool light tint)
	float SmallDarken{ 0.13f };					 // the faint soft darkening behind small objects (they get no cast shadow)
	std::uint8_t ShadowColor[3]{ 24, 14, 8 };	 // the colour of the shadows: dark brown, a cool slate on snow, a muted taupe on sand
};

/** How a plant gives way to a tank passing over it (background.json, "bend"; view only). */
struct DecorBend
{
	float SkewDegrees{ 24.0f }; // how far the top leans away at full press
	float Squash{ 0.3f };		// the share of its height it loses then
	float ReachTiles{ 0.9f };	// a tank this far from its centre starts to press it
	float Rate{ 12.0f };		// how fast it follows and springs back, per second
};

/** The decor of one tileset (configs/levels/background.json, "decor"): the sprites, how many of them, and the tint. */
class DecorSettings
{
public:
	/** Reads the entry of `InTileset` under `InNode` ("decor"); false (and no items) when the tileset has none. */
	bool Load(const IConfigNode& InNode, const std::string& InTileset);

	const TArray<DecorItemDef>& GetItems() const { return Items; }
	/** Clusters of small objects per open cell. */
	float GetGroundPerCell() const { return GroundPerCell; }
	/** Chance that a wall cell with open ground to its south gets tufts at its foot. */
	float GetFeetPerWall() const { return FeetPerWall; }
	/** Big objects per open cell. */
	float GetBigPerCell() const { return BigPerCell; }
	/** Patch decals per open cell. */
	float GetPatchPerCell() const { return PatchPerCell; }
	/** How strongly the soft light and dark drifts over the ground show (0 = off). */
	float GetMoodAmount() const { return MoodAmount; }
	/** Open cells around a big object that stay free of other big objects. */
	int GetBigSpacing() const { return BigSpacing; }
	const DecorGrounding& GetGrounding() const { return Grounding; }
	const DecorBend& GetBend() const { return Bend; }
	/** The tileset tint, 0..255 per channel. */
	const std::uint8_t* GetTint() const { return Tint; }
	bool IsEmpty() const { return Items.IsEmpty(); }

private:
	TArray<DecorItemDef> Items;
	float GroundPerCell{ 0.0f };
	float FeetPerWall{ 0.0f };
	float BigPerCell{ 0.0f };
	float PatchPerCell{ 0.0f };
	float MoodAmount{ 0.0f };
	int BigSpacing{ 4 };
	DecorGrounding Grounding;
	DecorBend Bend;
	std::uint8_t Tint[3]{ 255, 255, 255 };
};

/** One placed decor sprite. `Column` and `Row` are the base point in tiles (rows count from the top). */
struct DecorSprite
{
	float Column{ 0.0f };
	float Row{ 0.0f };
	int Item{ 0 }; // index into DecorSettings::GetItems()
	float Rotation{ 0.0f };
	float Scale{ 1.0f };
	float Squash{ 1.0f }; // vertical squash of this one sprite: small objects 0.7..0.85, big ones a little around 1 (the tileset's squash is applied on top)
	bool bFlip{ false };
};

/**
 * Decides where decor stands: groups of small objects on open ground (an anchor with a few companions close by), tufts at the
 * foot of walls, and a few big objects. It keeps off walls, other objects and the floor materials (water, mud, road, forest).
 * The same seed gives the same decor.
 */
class DecorPlacement
{
public:
	/** The squares a placed object blocks; empty when it is passable. */
	static TArray<DecorFootprint> GetFootprint(const DecorSprite& InSprite, const DecorItemDef& InItem);

	/**
	 * `InBlocked` (walls, spawns, other objects), `InWalls` and `InFloor` (a material other than the plain ground) hold one byte per
	 * cell, InColumns x InRows from the top; `InWalls` and `InFloor` may be empty.
	 */
	static TArray<DecorSprite> Place(int InColumns, int InRows, const TArray<std::uint8_t>& InBlocked, const TArray<std::uint8_t>& InWalls, const TArray<std::uint8_t>& InFloor, unsigned InSeed, const DecorSettings& InSettings);
};
} // namespace game::model
