#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "model/base/ConfigNode.h"
#include "model/render/GraphicsQuality.h"
#include "model/tilemerge/TileMergeSettingsFwd.h"
#include "model/tilemerge/WallProjection.h"
#include "templates\TTemplateHelper.h"

namespace game::model
{
/** The kinds of tile that merge into one shape. */
enum class EMergeMaterial
{
	Brick,
	Stone,
	Wood,
	Water,
	Forest,
	Dirt,
	Road,
	Count
};
static_assert(MergeMaterialCount == static_cast<int>(EMergeMaterial::Count));

/** Which implementation paints the merged shapes: Auto is the cached CPU baker; Reference is the plain CPU baker; Gpu is the fragment shader (its noise differs from the CPU look). */
enum class EMergeBakeBackend
{
	Auto,
	Reference,
	Cached,
	Gpu,
	Count
};

inline constexpr bool IsFloorMaterial(const EMergeMaterial InMaterial)
{
	return InMaterial == EMergeMaterial::Water || InMaterial == EMergeMaterial::Forest || InMaterial == EMergeMaterial::Dirt || InMaterial == EMergeMaterial::Road;
}

/** The seasonal look of one floor material: its color is multiplied by Mul (255 = unchanged), then Mix is blended in by Amount (fallen leaves, snow, ice). */
struct FloorSeasonTint
{
	std::array<float, 3> Mul{ 255.0f, 255.0f, 255.0f };
	std::array<float, 3> Mix{ 0.0f, 0.0f, 0.0f };
	float Amount{ 0.0f };
	bool IsIdentity() const { return Amount <= 0.0f && Mul[0] >= 255.0f && Mul[1] >= 255.0f && Mul[2] >= 255.0f; }
};

/** How one merge material shapes its edges. */
struct MergeMaterialSettings
{
	float CornerSharpness{ 0.0f };
	bool bHardBorder{ false };
};

/**
 * Look parameters of merged tiles (configs/balance/tile_merge.json): tile size inside its cell, corner and border
 * sharpness per material, overlay coverage and the easing time of a removed cell. Engine-free.
 */
class TileMergeSettings
{
public:
	void Load(const IConfigNode& InNode, std::string_view InTileset = {});

	float GetSize() const { return Size; }
	void SetSize(float InSize);
	float GetOverlayAmount() const { return OverlayAmount; }
	const std::array<std::uint8_t, 3>& GetOverlayColor() const { return OverlayColor; }
	/** The season of the tileset (tile_merge.json: "tileset_seasons", "seasons"): a tint per floor material. Identity for walls and when none is set. */
	const FloorSeasonTint& GetSeasonTint(EMergeMaterial InMaterial) const;
	const std::string& GetSeason() const { return Season; }
	int GetSubdivision() const { return Subdivision; }
	int GetBakeBudget() const { return BakeBudget; }
	EMergeBakeBackend GetBakeBackend() const { return BakeBackend; }
	void SetOverlayAmount(float InAmount);
	float GetFadeTime() const { return FadeTime; }
	float GetFloorHardBorder() const { return FloorHardBorder; }
	void SetFloorHardBorder(float InHardBorder);
	EWallViewMode GetWallView() const { return WallView; }
	void SetWallView(const EWallViewMode InView) { WallView = InView; }
	/** The camera's tilt; it shows only when the wall view is not straight down. */
	void SetProjection(const WallProjection& InProjection);
	bool IsSideView() const { return GetSideFacePx() > 0.0f; }
	float GetSideFacePx() const { return IsTilted() ? Projection.FacePx : 0.0f; }
	void SetSideFacePx(float InPixels);
	float GetTopSquash() const { return IsTilted() ? Projection.TopSquash : 1.0f; }
	float GetFrontSquash() const { return IsTilted() ? Projection.FrontSquash : 1.0f; }
	/** How far a wall's top stands out above its tile, hiding what is behind it. */
	float GetRisePx() const { return WallView == EWallViewMode::Raised ? Projection.GetRisePx(TexturePixelsPerTile) : 0.0f; }
	/** The same look for the floor, which lies flat. */
	TileMergeSettings ForFloor() const;
	bool IsShadowEnabled() const { return ShadowOpacity > 0.0f; }
	float GetShadowOpacity() const { return ShadowOpacity; }
	void SetShadowOpacity(float InOpacity);
	static constexpr float MaxShadowOffsetPx = 256.0f;
	static constexpr float MaxShadowLengthPx = 256.0f;
	static constexpr float TexturePixelsPerTile = 64.0f;
	static constexpr float MaxBump = 8.0f;
	static constexpr float MinEdgeLightPx = 0.5f;
	/** The shadow's reach in texture pixels: right and down, negative toward the left and up. */
	float GetShadowOffsetPx() const { return ShadowOffsetPx; }
	void SetShadowOffsetPx(float InPixels);
	float GetShadowLengthPx() const { return ShadowLengthPx; }
	void SetShadowLengthPx(float InPixels);
	/** Bump from the pattern's brightness along the light, for wall materials and for floor materials. */
	float GetWallBump() const { return WallBump; }
	void SetWallBump(float InBump);
	float GetFloorBump() const { return FloorBump; }
	/** How far across a wall edge the highlight and dark edge reach, in texture pixels. */
	float GetEdgeLightPx() const { return EdgeLightPx; }
	void SetEdgeLightPx(float InPixels);
	float GetFloorEdgeLight() const { return FloorEdgeLight; }
	float GetFloorEdgeDark() const { return FloorEdgeDark; }
	void SetFloorLight(float InEdgeLight, float InEdgeDark, float InBump);
	float GetEdgeLight() const { return EdgeLight; }
	void SetEdgeLight(float InLight);
	/** The darkening of the wall edges that face away from the light. */
	float GetEdgeDark() const { return EdgeDark; }
	void SetEdgeDark(float InDark);
	/** Unit vector toward the light in map space (x right, y down): the edges open that way are lit. */
	float GetEdgeLightDirX() const { return EdgeLightDirX; }
	float GetEdgeLightDirY() const { return EdgeLightDirY; }
	void SetEdgeLightDir(float InX, float InY);
	float GetShadowSoft() const { return ShadowSoft; }
	float GetRoundness() const { return Roundness; }
	void SetRoundness(float InRoundness);
	void SetCornerSharpness(EMergeMaterial InMaterial, float InSharpness);
	float GetHardBorder() const { return HardBorder; }
	void SetHardBorder(float InHardBorder);
	float GetPlaster() const { return Plaster; }
	/** Surface detail multiplied into the walls, grey 128 = no change (r brick, g concrete, b wood); empty = none.
	 *  GPU merge only, as the floor pictures. */
	const std::string& GetWallDetailPath() const { return WallDetailPath; }
	float GetWallDetailMix() const { return WallDetailMix; }
	/** Shape masks over 4x4 tiles, read at two scales (r plaster on bricks, g broken concrete); empty = the shader's noise. */
	const std::string& GetWallMasksPath() const { return WallMasksPath; }
	void SetPlaster(float InPlaster);
	float GetCracks() const { return Cracks; }
	void SetCracks(float InCracks);
	/** Brick rows seen across the top of a wall one tile deep. */
	float GetBrickTopRows() const { return BrickTopRows; }
	void SetBrickTopRows(float InRows);
	const MergeMaterialSettings& GetMaterial(EMergeMaterial InMaterial) const;
	bool IsEnabled() const { return bEnabled; }
	void SetEnabled(const bool bInEnabled) { bEnabled = bInEnabled; }
	int GetCellPixels() const { return CellPixels; }
	int GetChunkCells() const { return ChunkCells; }
	float GetThreshold() const { return 1.0f - Size * 0.5f; }
	float ResolveSize(std::uint32_t InSeed) const;
	float ResolveThreshold(std::uint32_t InSeed) const { return 1.0f - ResolveSize(InSeed) * 0.5f; }
	void SetSizeRange(float InMin, float InMax);

	/** Overrides enabled, cell_pixels and bake_backend with the "quality" entry of the level; a missing entry changes nothing. */
	void ApplyQuality(const IConfigNode& InNode, GraphicsQuality InQuality);
	/** The pixel art style has its own forest textures ("pixel_art"); without the entry the forest keeps the tileset's pixel tiles. */
	void ApplyPixelArt(const IConfigNode& InNode);
	/** The look of the shores of water, mud and road ("shore" in tile_merge.json); all are multipliers, 0 turns an effect off. */
	struct ShoreLook
	{
		float Width{ 1.0f };						  // band width
		float Ragged{ 1.0f };						  // how far the two-scale noise moves the border
		float Wet{ 0.6f };							  // wet darkening, submerged edge
		float Halo{ 0.6f };							  // wet ground outside the border
		float Foam{ 0.7f };							  // thin foam and ripple line at the waterline
		float Lip{ 0.6f };							  // raised lip and glints of the mud
		float Puddles{ 0.6f };						  // puddles inside the mud
		float Splatter{ 0.6f };						  // mud specks outside the border
		float HaloWidth{ 1.0f };					  // width of the wet ground outside
		float HaloCrisp{ 0.0f };					  // 0 = a soft gradient, 1 = crisp lumps (slush)
		float HaloColor[3]{ -1.0f, -1.0f, -1.0f };	  // wet ground colour; negative = by material
		float FoamColor[3]{ 236.0f, 246.0f, 246.0f }; // foam of the waterline (dirtier on mud, grey on asphalt)
		float SandColor[3]{ 0.0f, 0.0f, 0.0f };		  // sand that fills the dark hollows of the mud
		float RoadBump{ 1.0f };						  // share of the floor relief the road keeps (0 = flat: a road of pavers with sharp joints)
		float Sand{ 0.0f };							  // how much of the mud is covered by sand (0 = none)
		float Soft{ 0.05f };						  // softness of the border itself (half width of its fade, in coverage)
	};
	/**
	 * The base ground as a blend of a few big seamless pictures (the "splat" look): at the start of a level one picture of the whole map is
	 * mixed from them by smooth noise, so a patch of another ground can be many tiles wide. Off unless the tileset names a texture.
	 */
	struct SplatLook
	{
		std::string Texture; // a strip of Count square pictures side by side; the first is the base, the others lie over it in patches
		int Count{ 0 };
		float TextureTiles{ 4.0f }; // tiles one picture covers before it repeats
		float PatchTiles{ 9.0f };	// size of a patch, in tiles
		float Sharp{ 0.1f };		// softness of the border between two grounds
		float Detail{ 0.5f };		// how much the brightness of the pictures shapes the border (ragged, natural)
		float Bump{ 0.0f };			// relief: the brightness of the ground is read as height and lit from the sun side (0 = flat)
		// grass blades of the relief (columns and rows of blade cells per tile, lean towards the tip, share of a cell a blade fills, strength; strength 0 = none)
		float BladeColumns{ 12.0f };
		float BladeRows{ 3.0f };
		float BladeLean{ 1.4f };
		float BladeLength{ 0.7f };
		float BladeStrength{ 2.0f };
		float Coverage[3]{ 0.3f, 0.15f, 0.0f }; // share of the map that picture 2, 3 and 4 take
		bool IsEnabled() const { return !Texture.empty() && Count >= 2; }
	};
	const SplatLook& GetSplat() const { return Splat; }
	const ShoreLook& GetShore() const { return Shore; }
	/** Width of the ragged rim of the unmerged forest cells, in pixels of a 32 px tile. */
	float GetForestEdgePx() const { return ForestEdgePx; }
	/** True when the tileset's atlas holds its own water, dirt and road pictures ("ground_art"): drawn untinted, with a ragged edge. */
	bool HasGroundArt() const { return bGroundArt && !TexturePath.empty(); }
	/** How many tiles one repeat of a water, dirt or road picture covers. */
	float GetGroundTextureTiles() const { return TextureTiles; }
	float GetPickBudgetMs() const { return PickBudgetMs; }
	bool HasMipmaps() const { return bMipmaps; }
	/** Pattern detail of the GPU shader: 2 draws a brick wall with four times as many bricks, as if scaled down by half. */
	float GetPatternScale() const { return PatternScale; }
	/** Realistic floor look: a materials atlas (2x2: water, forest, dirt, road) sampled by the GPU shader instead of the procedural patterns. */
	const std::string& GetTexturePath() const { return TexturePath; }
	/** 0 = procedural patterns only, 1 = the atlas only; empty path or 0 disables the texture look. */
	float GetTextureMix() const { return TexturePath.empty() ? 0.0f : TextureMix; }
	/** How many tiles one repeat of a material texture covers. */
	float GetTextureTiles() const { return TextureTiles; }
	/** Same for the forest slot, whose trees are larger than the other materials patterns. */
	float GetForestTextureTiles() const { return ForestTextureTiles * ForestScale; }
	/** Same for one repeat of the canopy. */
	float GetCanopyTextureTiles() const { return TextureTiles * ForestScale; }
	/** RGBA leaf net drawn above the tanks over forest cells (render layer canopy); empty = no canopy. */
	const std::string& GetCanopyTexturePath() const { return CanopyTexturePath; }
	/** Files of the tree clumps drawn above the tanks along the edge of a forest: <path>_<index>.png; empty = none. */
	const std::string& GetTreeSpritePath() const { return TreeSpritePath; }
	int GetTreeSpriteCount() const { return TreeSpriteCount; }
	/** Width of one clump sprite in tiles. */
	float GetTreeSpriteTiles() const { return TreeSpriteTiles; }
	/** Chance that a forest cell on the edge gets a clump. */
	float GetTreeSpriteDensity() const { return TreeSpriteDensity; }
	static std::string_view GetMaterialKey(EMergeMaterial InMaterial);
	static bool FindMaterial(std::string_view InKey, EMergeMaterial& OutMaterial);

private:
	bool IsTilted() const { return WallView != EWallViewMode::TopDown; }
	void LoadBakeBackend(const IConfigNode& InNode);
	void LoadOverlay(const IConfigNode& InNode, std::string_view InTileset);
	void LoadSeason(const IConfigNode& InNode, std::string_view InTileset);
	void LoadSize(const IConfigNode& InNode, std::string_view InTileset);
	void LoadGlobalShadow(const IConfigNode& InNode);

	bool bEnabled{ true };
	EWallViewMode WallView{ EWallViewMode::InTile };
	WallProjection Projection;
	float BrickTopRows{ 2.75f };
	int Subdivision{ 4 };
	int BakeBudget{ 4 };
	float PickBudgetMs{ 10.0f };
	bool bMipmaps{ false };
	float PatternScale{ 1.0f };
	std::string TexturePath;
	std::string CanopyTexturePath;
	std::string Tileset;
	std::string TreeSpritePath;
	int TreeSpriteCount{ 6 };
	float TreeSpriteTiles{ 3.2f };
	float TreeSpriteDensity{ 0.5f };
	float TextureMix{ 0.0f };
	float TextureTiles{ 4.0f };
	float ForestTextureTiles{ 4.0f };
	float ForestScale{ 1.0f };
	bool bGroundArt{ false };
	float ForestEdgePx{ 8.0f };
	ShoreLook Shore;
	SplatLook Splat;
	EMergeBakeBackend BakeBackend{ EMergeBakeBackend::Auto };
	std::array<std::uint8_t, 3> OverlayColor{ 236, 236, 240 };
	int CellPixels{ 32 };
	int ChunkCells{ 8 };
	float Size{ 0.9f };
	bool bHasSizeRange{ false };
	float SizeMin{ 0.9f };
	float SizeMax{ 0.9f };
	float OverlayAmount{ 0.3f };
	std::string Season;
	std::array<FloorSeasonTint, 4> SeasonTints{};
	float FadeTime{ 0.25f };
	float HardBorder{ 0.3f };
	float FloorHardBorder{ 0.0f };
	float ShadowOpacity{ 0.5f };
	float ShadowOffsetPx{ 12.0f };
	float ShadowLengthPx{ 24.0f };
	float ShadowSoft{ 0.15f };
	float EdgeLight{ 0.3f };
	float EdgeDark{ 0.0f };
	float WallBump{ 0.0f };
	float EdgeLightPx{ 2.0f };
	float FloorBump{ 0.0f };
	float FloorEdgeLight{ 0.0f };
	float FloorEdgeDark{ 0.0f };
	float EdgeLightDirX{ -0.7071f };
	float EdgeLightDirY{ -0.7071f };
	float Roundness{ 0.6f };
	float Plaster{ 0.45f };
	std::string WallDetailPath;
	float WallDetailMix{ 1.0f };
	std::string WallMasksPath;
	float Cracks{ 0.5f };
	std::array<MergeMaterialSettings, MergeMaterialCount> Materials{
		MergeMaterialSettings{ 1.0f, true }, MergeMaterialSettings{ 1.0f, true }, MergeMaterialSettings{ 1.0f, true },
		MergeMaterialSettings{ 0.0f, false }, MergeMaterialSettings{ 0.15f, false },
		MergeMaterialSettings{ 0.3f, false }, MergeMaterialSettings{ 1.0f, true }
	};
};
} // namespace game::model

DECLARE_ENUM_RANGE_BY_COUNT(game::model::EMergeMaterial)