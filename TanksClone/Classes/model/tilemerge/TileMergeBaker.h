#pragma once

#include <cstddef>
#include <cstdint>

#include "model/tilemerge/IMergeBaker.h"
#include "model/tilemerge/MergeMaterialPainter.h"

namespace game::model
{
class TileMergeField;
}

namespace game::model
{
/** A rectangle of map cells to bake, with the pixels each cell gets. */
struct MergeChunk
{
	int FirstColumn{ 0 };
	int FirstRow{ 0 };
	int Columns{ 0 };
	int Rows{ 0 };
	int CellPixels{ 64 };
	int PadPixels{ 0 };

	int GetWidth() const { return Columns * CellPixels + 2 * PadPixels; }
	int GetHeight() const { return Rows * CellPixels + 2 * PadPixels; }
	size_t GetByteCount() const { return static_cast<size_t>(GetWidth()) * static_cast<size_t>(GetHeight()) * 4; }
};

/**
 * Paints the merged shape of a TileMergeField into RGBA pixels, chunk by chunk. Every material is generated per pixel
 * from a seeded noise (brick with mortar and plaster, stone with cracks and rust, wood planks, water, forest), so there
 * is no repeating pattern and no hand-made tile set; an overlay (snow, dirt, sand) specks the surface. Pixels depend
 * only on the map position and the seed, so chunks join without seams. With a subdivision the field cells are that
 * many times smaller than a tile (walls chip in sub-cells); textures still use whole-tile coordinates. Engine-free; row 0 of the output is the top.
 */
class TileMergeBaker : public IMergeBaker
{
public:
	TileMergeBaker(const TileMergeSettings& InSettings, std::uint32_t InSeed, int InSubdivision = 1);

	void SetSeed(std::uint32_t InSeed) override;
	void SetWallImages(const MergeImage* InDetail, const MergeImage* InMasks) override { Painter.SetWallImages(InDetail, InMasks); }
	void Bake(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* OutRgba) const override;
	void BakeShadow(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* OutRgba) const override;
	void MaskOverhang(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* InOutRgba) const override;
	const char* GetName() const override { return "reference"; }

protected:
	/** The bake itself, for any sampler with the field's query methods (the field, or a cache of it). */
	template <typename TSampler>
	void BakeWith(const TSampler& InField, const MergeChunk& InChunk, std::uint8_t* OutRgba) const;
	template <typename TSampler>
	void BakeShadowWith(const TSampler& InField, const MergeChunk& InChunk, std::uint8_t* OutRgba) const;
	/** The same bake through a MergeFieldCache of the chunk's surroundings: identical pixels, much faster. */
	void BakeCached(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* OutRgba) const;
	void BakeShadowCached(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* OutRgba) const;
	/** Cells around a chunk that a pixel of it can read: the face, edge light and shadow reach plus the field's own search. */
	int ComputeReachCells() const;
	const TileMergeSettings& GetSettings() const { return Settings; }
	int GetSubdivision() const { return Subdivision; }

private:
	template <typename TSampler>
	float EdgeLightShade(const TSampler& InField, float InX, float InY) const;
	template <typename TSampler>
	float FacePosition(const TSampler& InField, float InX, float InY) const;
	/** The light on a front face at this share of its height. */
	static float FaceShade(float InPosition);

	const TileMergeSettings& Settings;
	std::uint32_t Seed;
	float CoverageThreshold;
	int Subdivision;
	MergeMaterialPainter Painter;
};
} // namespace game::model
