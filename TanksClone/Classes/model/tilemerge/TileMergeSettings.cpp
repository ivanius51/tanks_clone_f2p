#include "model/tilemerge/TileMergeSettings.h"

#include <algorithm>
#include <cmath>

namespace game::model
{
namespace
{
	constexpr float MinSize{ 0.6f };
	constexpr float MaxSize{ 1.0f };
	constexpr float MaxOverlay{ 0.6f };
	constexpr std::uint32_t SizeHashMultiplier{ 2654435761u };
	constexpr float SizeHashScale{ 16777216.0f };
}

void TileMergeSettings::Load(const IConfigNode& InNode, const std::string_view InTileset)
{
	Tileset = InTileset;
	TArray<std::string> ArtTilesets;
	InNode.TryRead("ground_art", ArtTilesets);
	bGroundArt = std::find(ArtTilesets.begin(), ArtTilesets.end(), Tileset) != ArtTilesets.end();
	ForestEdgePx = std::clamp(InNode.GetValueOr("forest_edge_px", ForestEdgePx), 0.0f, 16.0f);
	if (const IConfigNode* const ShoreNode = InNode.FindChild("shore"))
	{
		// the shared values first, then the entry of this tileset (snow: a narrow cool slush band, desert: a narrow warm one)
		const IConfigNode* const Own = ShoreNode->FindChild("tilesets") ? ShoreNode->FindChild("tilesets")->FindChild(Tileset) : nullptr;
		const auto Read = [&](const char* const InKey, const float InValue)
		{
			return Own && Own->Has(InKey) ? Own->GetValueOr(InKey, InValue) : ShoreNode->GetValueOr(InKey, InValue);
		};
		Shore.Width = std::clamp(Read("width", Shore.Width), 0.2f, 3.0f);
		Shore.Ragged = std::clamp(Read("ragged", Shore.Ragged), 0.0f, 2.0f);
		Shore.Wet = std::clamp(Read("wet", Shore.Wet), 0.0f, 1.5f);
		Shore.Halo = std::clamp(Read("halo", Shore.Halo), 0.0f, 1.5f);
		Shore.Foam = std::clamp(Read("foam", Shore.Foam), 0.0f, 1.5f);
		Shore.Lip = std::clamp(Read("lip", Shore.Lip), 0.0f, 1.5f);
		Shore.Puddles = std::clamp(Read("puddles", Shore.Puddles), 0.0f, 1.5f);
		Shore.Splatter = std::clamp(Read("splatter", Shore.Splatter), 0.0f, 1.5f);
		Shore.Soft = std::clamp(Read("soft", Shore.Soft), 0.01f, 0.2f);
		Shore.HaloWidth = std::clamp(Read("halo_width", Shore.HaloWidth), 0.1f, 3.0f);
		Shore.HaloCrisp = std::clamp(Read("halo_crisp", Shore.HaloCrisp), 0.0f, 1.0f);
		Shore.Sand = std::clamp(Read("sand", Shore.Sand), 0.0f, 1.0f);
		Shore.RoadBump = std::clamp(Read("road_bump", Shore.RoadBump), 0.0f, 1.0f);
		const auto ReadColor = [&](const char* const InKey, float* const OutColor)
		{
			TArray<float> Color;
			if ((Own && Own->TryRead(InKey, Color)) || ShoreNode->TryRead(InKey, Color))
			{
				for (std::size_t Index = 0; Index < 3 && Index < Color.Size(); ++Index)
				{
					OutColor[Index] = Color[Index];
				}
			}
		};
		ReadColor("halo_color", Shore.HaloColor);
		ReadColor("foam_color", Shore.FoamColor);
		ReadColor("sand_color", Shore.SandColor);
	}
	if (const IConfigNode* const SplatNode = InNode.FindChild("splat"))
	{
		if (const IConfigNode* const Own = SplatNode->FindChild("tilesets") ? SplatNode->FindChild("tilesets")->FindChild(Tileset) : nullptr)
		{
			Splat.Texture = Own->GetValueOr("texture", std::string());
			Splat.Count = std::clamp(Own->GetValueOr("count", 0), 0, 4);
			Splat.TextureTiles = std::clamp(Own->GetValueOr("texture_tiles", Splat.TextureTiles), 1.0f, 16.0f);
			Splat.PatchTiles = std::clamp(Own->GetValueOr("patch_tiles", Splat.PatchTiles), 2.0f, 64.0f);
			Splat.Sharp = std::clamp(Own->GetValueOr("sharp", Splat.Sharp), 0.01f, 0.5f);
			Splat.Detail = std::clamp(Own->GetValueOr("detail", Splat.Detail), 0.0f, 2.0f);
			Splat.BladeColumns = std::clamp(Own->GetValueOr("blade_columns", Splat.BladeColumns), 1.0f, 128.0f);
			Splat.BladeRows = std::clamp(Own->GetValueOr("blade_rows", Splat.BladeRows), 0.5f, 64.0f);
			Splat.BladeLean = std::clamp(Own->GetValueOr("blade_lean", Splat.BladeLean), 0.0f, 3.0f);
			Splat.BladeLength = std::clamp(Own->GetValueOr("blade_length", Splat.BladeLength), 0.1f, 1.0f);
			Splat.BladeStrength = std::clamp(Own->GetValueOr("blade_strength", Splat.BladeStrength), 0.0f, 8.0f);
			Splat.Bump = std::clamp(Own->GetValueOr("bump", Splat.Bump), 0.0f, 4.0f);
			TArray<float> Coverage;
			if (Own->TryRead("coverage", Coverage))
			{
				for (std::size_t Index = 0; Index < 3 && Index < Coverage.Size(); ++Index)
				{
					Splat.Coverage[Index] = std::clamp(Coverage[Index], 0.0f, 1.0f);
				}
			}
		}
	}
	bEnabled = InNode.GetValueOr("enabled", bEnabled);
	CellPixels = std::clamp(InNode.GetValueOr("cell_pixels", CellPixels), 8, 128);
	ChunkCells = std::clamp(InNode.GetValueOr("chunk_cells", ChunkCells), 2, 32);
	SetSize(InNode.GetValueOr("size", Size));
	Subdivision = std::clamp(InNode.GetValueOr("wall_subdivision", Subdivision), 1, 8);
	BakeBudget = std::clamp(InNode.GetValueOr("bake_budget", BakeBudget), 1, 64);
	PickBudgetMs = InNode.GetValueOr("pick_budget_ms", PickBudgetMs);
	LoadBakeBackend(InNode);
	LoadOverlay(InNode, InTileset);
	LoadSeason(InNode, InTileset);
	LoadSize(InNode, InTileset);
	FadeTime = InNode.GetValueOr("fade_time", FadeTime);
	SetHardBorder(InNode.GetValueOr("hard_border", HardBorder));
	SetRoundness(InNode.GetValueOr("roundness", Roundness));
	SetFloorHardBorder(InNode.GetValueOr("floor_hard_border", FloorHardBorder));
	SetSideFacePx(InNode.GetValueOr("side_face_px", Projection.FacePx));
	LoadGlobalShadow(InNode);
	SetEdgeLight(InNode.GetValueOr("edge_light", EdgeLight));
	SetEdgeDark(InNode.GetValueOr("edge_dark", EdgeDark));
	Plaster = std::clamp(InNode.GetValueOr("plaster", Plaster), 0.0f, 1.0f);
	Cracks = std::clamp(InNode.GetValueOr("cracks", Cracks), 0.0f, 1.0f);
	WallDetailPath = InNode.GetValueOr("wall_detail", WallDetailPath);
	WallDetailMix = std::clamp(InNode.GetValueOr("wall_detail_mix", WallDetailMix), 0.0f, 1.0f);
	WallMasksPath = InNode.GetValueOr("wall_masks", WallMasksPath);
	SetBrickTopRows(InNode.GetValueOr("brick_top_rows", BrickTopRows));
	for (int Index = 0; Index < MergeMaterialCount; ++Index)
	{
		const IConfigNode* const Child = InNode.FindChild(GetMaterialKey(static_cast<EMergeMaterial>(Index)));
		if (!Child)
		{
			continue;
		}
		MergeMaterialSettings& Material{ Materials[static_cast<size_t>(Index)] };
		Material.CornerSharpness = std::clamp(Child->GetValueOr("corner_sharpness", Material.CornerSharpness), 0.0f, 1.0f);
		Material.bHardBorder = Child->GetValueOr("hard_border", Material.bHardBorder);
	}
}

void TileMergeSettings::ApplyPixelArt(const IConfigNode& InNode)
{
	const IConfigNode* const Pixel = InNode.FindChild("pixel_art");
	TexturePath = Pixel ? Pixel->GetValueOr("floor_texture", "") : "";
	CanopyTexturePath = Pixel ? Pixel->GetValueOr("canopy_texture", "") : "";
	for (std::string* const Path : { &TexturePath, &CanopyTexturePath })
	{
		if (const std::size_t Marker = Path->find("{tileset}"); Marker != std::string::npos)
		{
			Path->replace(Marker, 9, Tileset);
		}
	}
	TextureTiles = Pixel ? std::clamp(Pixel->GetValueOr("floor_texture_tiles", 4.0f), 0.5f, 32.0f) : TextureTiles;
	ForestTextureTiles = Pixel ? std::clamp(Pixel->GetValueOr("forest_texture_tiles", TextureTiles), 0.5f, 64.0f) : ForestTextureTiles;
	ForestScale = 1.0f;
}

void TileMergeSettings::ApplyQuality(const IConfigNode& InNode, const GraphicsQuality InQuality)
{
	const IConfigNode* const Levels = InNode.FindChild("quality");
	const IConfigNode* const Level = Levels ? Levels->FindChild(std::string(GetGraphicsQualityKey(InQuality))) : nullptr;
	if (!Level)
	{
		return;
	}
	bEnabled = Level->GetValueOr("enabled", bEnabled);
	CellPixels = std::clamp(Level->GetValueOr("cell_pixels", CellPixels), 8, 128);
	bMipmaps = Level->GetValueOr("mipmaps", false);
	PatternScale = std::clamp(Level->GetValueOr("pattern_scale", 1.0f), 1.0f, 4.0f);
	TexturePath = Level->GetValueOr("floor_texture", "");
	if (const std::size_t Marker = TexturePath.find("{tileset}"); Marker != std::string::npos)
	{
		TexturePath.replace(Marker, 9, Tileset); // the forest ground of the atlas is drawn over that tileset's own ground tiles
	}
	TextureMix = std::clamp(Level->GetValueOr("floor_texture_mix", 1.0f), 0.0f, 1.0f);
	CanopyTexturePath = Level->GetValueOr("canopy_texture", "");
	if (const std::size_t Marker = CanopyTexturePath.find("{tileset}"); Marker != std::string::npos)
	{
		CanopyTexturePath.replace(Marker, 9, Tileset);
	}
	TextureTiles = std::clamp(Level->GetValueOr("floor_texture_tiles", 4.0f), 0.5f, 32.0f);
	ForestTextureTiles = std::clamp(Level->GetValueOr("forest_texture_tiles", TextureTiles), 0.5f, 64.0f);
	ForestScale = std::clamp(Level->GetValueOr("forest_scale", 1.0f), 0.25f, 4.0f);
	TreeSpritePath = Level->GetValueOr("tree_sprites", "");
	if (const std::size_t Marker = TreeSpritePath.find("{tileset}"); Marker != std::string::npos)
	{
		TreeSpritePath.replace(Marker, 9, Tileset);
	}
	TreeSpriteCount = std::clamp(Level->GetValueOr("tree_sprite_count", 6), 1, 32);
	TreeSpriteTiles = std::clamp(Level->GetValueOr("tree_sprite_tiles", 3.2f), 0.5f, 12.0f);
	TreeSpriteDensity = std::clamp(Level->GetValueOr("tree_sprite_density", 0.5f), 0.0f, 1.0f);
	SetSideFacePx(Level->GetValueOr("side_face_px", Projection.FacePx));
	LoadBakeBackend(*Level);
}

void TileMergeSettings::LoadBakeBackend(const IConfigNode& InNode)
{
	const std::string Name{ InNode.GetValueOr("bake_backend", "auto") };
	if (Name == "reference")
	{
		BakeBackend = EMergeBakeBackend::Reference;
	}
	else if (Name == "cached")
	{
		BakeBackend = EMergeBakeBackend::Cached;
	}
	else if (Name == "gpu")
	{
		BakeBackend = EMergeBakeBackend::Gpu;
	}
	else if (Name == "auto")
	{
		BakeBackend = EMergeBakeBackend::Auto;
	}
}

void TileMergeSettings::LoadOverlay(const IConfigNode& InNode, const std::string_view InTileset)
{
	if (InTileset.empty())
	{
		return;
	}
	OverlayAmount = 0.0f;
	const IConfigNode* const Overlays = InNode.FindChild("overlays");
	const IConfigNode* const Overlay = Overlays ? Overlays->FindChild(InTileset) : nullptr;
	if (!Overlay)
	{
		return;
	}
	SetOverlayAmount(Overlay->GetValueOr("amount", 0.0f));
	TArray<int> Color;
	Overlay->TryRead("color", Color);
	for (size_t Channel = 0; Channel < OverlayColor.size() && Channel < Color.Size(); ++Channel)
	{
		OverlayColor[Channel] = static_cast<std::uint8_t>(std::clamp(Color[Channel], 0, 255));
	}
}

const FloorSeasonTint& TileMergeSettings::GetSeasonTint(const EMergeMaterial InMaterial) const
{
	static const FloorSeasonTint Identity;
	return IsFloorMaterial(InMaterial) ? SeasonTints[static_cast<size_t>(InMaterial) - static_cast<size_t>(EMergeMaterial::Water)] : Identity;
}

void TileMergeSettings::LoadSeason(const IConfigNode& InNode, const std::string_view InTileset)
{
	SeasonTints = {};
	Season.clear();
	const IConfigNode* const Names = InNode.FindChild("tileset_seasons");
	if (InTileset.empty() || !Names)
	{
		return;
	}
	Season = Names->GetValueOr(std::string(InTileset), std::string());
	const IConfigNode* const Seasons = InNode.FindChild("seasons");
	const IConfigNode* const Tints = Seasons ? Seasons->FindChild(Season) : nullptr;
	if (!Tints)
	{
		return;
	}
	for (size_t Index = 0; Index < SeasonTints.size(); ++Index)
	{
		const IConfigNode* const Entry = Tints->FindChild(GetMaterialKey(static_cast<EMergeMaterial>(static_cast<size_t>(EMergeMaterial::Water) + Index)));
		if (!Entry)
		{
			continue;
		}
		TArray<int> Mul;
		TArray<int> Mix;
		Entry->TryRead("mul", Mul);
		Entry->TryRead("mix", Mix);
		for (size_t Channel = 0; Channel < 3; ++Channel)
		{
			SeasonTints[Index].Mul[Channel] = Channel < Mul.Size() ? static_cast<float>(std::clamp(Mul[Channel], 0, 255)) : 255.0f;
			SeasonTints[Index].Mix[Channel] = Channel < Mix.Size() ? static_cast<float>(std::clamp(Mix[Channel], 0, 255)) : 0.0f;
		}
		SeasonTints[Index].Amount = std::clamp(Entry->GetValueOr("amount", 0.0f), 0.0f, 0.8f);
	}
}

void TileMergeSettings::LoadGlobalShadow(const IConfigNode& InNode)
{
	const IConfigNode* const Shadow = InNode.FindChild("global_shadow");
	if (!Shadow)
	{
		return;
	}
	SetShadowOpacity(Shadow->GetValueOr("opacity", ShadowOpacity));
	SetShadowOffsetPx(Shadow->GetValueOr("offset_px", ShadowOffsetPx));
	SetShadowLengthPx(Shadow->GetValueOr("length_px", ShadowLengthPx));
	ShadowSoft = std::clamp(Shadow->GetValueOr("soft", ShadowSoft), 0.02f, 0.5f);
}

void TileMergeSettings::LoadSize(const IConfigNode& InNode, const std::string_view InTileset)
{
	bHasSizeRange = false;
	if (InTileset.empty())
	{
		return;
	}
	const IConfigNode* const Sizes = InNode.FindChild("sizes");
	const IConfigNode* const Range = Sizes ? Sizes->FindChild(InTileset) : nullptr;
	if (!Range)
	{
		return;
	}
	SetSizeRange(Range->GetValueOr("min", Size), Range->GetValueOr("max", Size));
}

void TileMergeSettings::SetSize(const float InSize)
{
	Size = std::clamp(InSize, MinSize, MaxSize);
	bHasSizeRange = false;
}

void TileMergeSettings::SetSizeRange(const float InMin, const float InMax)
{
	SizeMin = std::clamp(std::min(InMin, InMax), MinSize, MaxSize);
	SizeMax = std::clamp(std::max(InMin, InMax), MinSize, MaxSize);
	bHasSizeRange = true;
}

float TileMergeSettings::ResolveSize(const std::uint32_t InSeed) const
{
	if (!bHasSizeRange)
	{
		return Size;
	}
	const std::uint32_t Mixed{ InSeed * SizeHashMultiplier };
	const float Fraction{ static_cast<float>((Mixed ^ (Mixed >> 15)) >> 8) / SizeHashScale };
	return SizeMin + (SizeMax - SizeMin) * Fraction;
}

void TileMergeSettings::SetOverlayAmount(const float InAmount)
{
	OverlayAmount = std::clamp(InAmount, 0.0f, MaxOverlay);
}

void TileMergeSettings::SetFloorHardBorder(const float InHardBorder)
{
	FloorHardBorder = std::clamp(InHardBorder, 0.0f, 1.0f);
}

void TileMergeSettings::SetSideFacePx(const float InPixels)
{
	Projection.FacePx = std::clamp(InPixels, 0.0f, TexturePixelsPerTile);
}

void TileMergeSettings::SetProjection(const WallProjection& InProjection)
{
	SetSideFacePx(InProjection.FacePx);
	Projection.TopSquash = std::clamp(InProjection.TopSquash, 0.2f, 1.0f);
	Projection.FrontSquash = std::clamp(InProjection.FrontSquash, 0.2f, 1.0f);
}

TileMergeSettings TileMergeSettings::ForFloor() const
{
	TileMergeSettings Floor{ *this };
	Floor.SetWallView(EWallViewMode::TopDown);
	return Floor;
}

void TileMergeSettings::SetShadowOpacity(const float InOpacity)
{
	ShadowOpacity = std::clamp(InOpacity, 0.0f, 1.0f);
}

void TileMergeSettings::SetShadowOffsetPx(const float InPixels)
{
	ShadowOffsetPx = std::clamp(InPixels, -MaxShadowOffsetPx, MaxShadowOffsetPx);
}

void TileMergeSettings::SetShadowLengthPx(const float InPixels)
{
	ShadowLengthPx = std::clamp(InPixels, -MaxShadowLengthPx, MaxShadowLengthPx);
}

void TileMergeSettings::SetEdgeLight(const float InLight)
{
	EdgeLight = std::clamp(InLight, 0.0f, 1.0f);
}

void TileMergeSettings::SetWallBump(const float InBump)
{
	WallBump = std::clamp(InBump, 0.0f, MaxBump);
}

void TileMergeSettings::SetEdgeLightPx(const float InPixels)
{
	EdgeLightPx = std::clamp(InPixels, MinEdgeLightPx, MaxBump);
}

void TileMergeSettings::SetFloorLight(const float InEdgeLight, const float InEdgeDark, const float InBump)
{
	FloorEdgeLight = std::clamp(InEdgeLight, 0.0f, 1.0f);
	FloorEdgeDark = std::clamp(InEdgeDark, 0.0f, 1.0f);
	FloorBump = std::clamp(InBump, 0.0f, MaxBump);
}

void TileMergeSettings::SetEdgeDark(const float InDark)
{
	EdgeDark = std::clamp(InDark, 0.0f, 1.0f);
}

void TileMergeSettings::SetEdgeLightDir(const float InX, const float InY)
{
	const float Length{ std::sqrt(InX * InX + InY * InY) };
	if (Length <= 0.0f)
	{
		return;
	}
	EdgeLightDirX = InX / Length;
	EdgeLightDirY = InY / Length;
}

void TileMergeSettings::SetRoundness(const float InRoundness)
{
	Roundness = std::clamp(InRoundness, 0.0f, 1.0f);
}

void TileMergeSettings::SetCornerSharpness(const EMergeMaterial InMaterial, const float InSharpness)
{
	Materials[static_cast<size_t>(InMaterial)].CornerSharpness = std::clamp(InSharpness, 0.0f, 1.0f);
}

void TileMergeSettings::SetHardBorder(const float InHardBorder)
{
	HardBorder = std::clamp(InHardBorder, 0.0f, 1.0f);
}

void TileMergeSettings::SetBrickTopRows(const float InRows)
{
	BrickTopRows = std::clamp(InRows, 1.0f, 6.0f);
}

void TileMergeSettings::SetPlaster(const float InPlaster)
{
	Plaster = std::clamp(InPlaster, 0.0f, 1.0f);
}

void TileMergeSettings::SetCracks(const float InCracks)
{
	Cracks = std::clamp(InCracks, 0.0f, 1.0f);
}

const MergeMaterialSettings& TileMergeSettings::GetMaterial(const EMergeMaterial InMaterial) const
{
	return Materials[static_cast<size_t>(InMaterial)];
}

bool TileMergeSettings::FindMaterial(const std::string_view InKey, EMergeMaterial& OutMaterial)
{
	for (int Index = 0; Index < MergeMaterialCount; ++Index)
	{
		if (GetMaterialKey(static_cast<EMergeMaterial>(Index)) == InKey)
		{
			OutMaterial = static_cast<EMergeMaterial>(Index);
			return true;
		}
	}
	return false;
}

std::string_view TileMergeSettings::GetMaterialKey(const EMergeMaterial InMaterial)
{
	switch (InMaterial)
	{
	case EMergeMaterial::Brick:
		return "brick";
	case EMergeMaterial::Stone:
		return "stone";
	case EMergeMaterial::Wood:
		return "wood";
	case EMergeMaterial::Water:
		return "water";
	case EMergeMaterial::Forest:
		return "forest";
	case EMergeMaterial::Dirt:
		return "dirt";
	case EMergeMaterial::Road:
		return "road";
	case EMergeMaterial::Count:
		break;
	}
	return "brick";
}
} // namespace game::model
