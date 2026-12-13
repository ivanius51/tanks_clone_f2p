#pragma once

#include <cstdint>

#include "model/tilemerge/TileMergeSettingsFwd.h"
#include "templates/TContainers.h"

namespace game::model
{
/** A color while it is being mixed, channels 0..255. */
struct MergeColor
{
	float R{ 0.0f };
	float G{ 0.0f };
	float B{ 0.0f };
};

/** Where on a wall a pixel is: on the front face (Below texture units under the top edge at line Lip) or just above it. */
struct FacePoint
{
	bool bOnFace{ false };
	bool bNearLip{ false };
	float Below{ 0.0f };
	float Lip{ 0.0f };
};

/** An RGBA picture read by the painter, repeating in both directions (the wall detail and the wall masks). Engine-free. */
struct MergeImage
{
	int Width{ 0 };
	int Height{ 0 };
	TArray<std::uint8_t> Rgba;

	bool IsEmpty() const { return Width <= 0 || Height <= 0 || Rgba.Size() < static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4; }
	/** One channel at (InU, InV) in 0..1 of the picture, wrapped and filtered between the four nearest pixels, 0..1. */
	float Sample(float InU, float InV, int InChannel) const;
};

/**
 * The surfaces of merged tiles, generated per pixel from a seeded noise: brick, concrete, logs, water, forest, dirt, road
 * and the overlay specks. It knows nothing of shapes; positions are in tiles. Engine-free.
 */
class MergeMaterialPainter
{
public:
	MergeMaterialPainter(const TileMergeSettings& InSettings, std::uint32_t InSeed);

	void SetSeed(const std::uint32_t InSeed) { Seed = InSeed; }
	/** The pictures the GPU shader reads (wall detail, wall masks); null or empty keeps the noise-only look. Not owned. */
	void SetWallImages(const MergeImage* InDetail, const MergeImage* InMasks);
	float Hash(int InX, int InY) const;
	float Noise(float InX, float InY) const;
	MergeColor Fill(EMergeMaterial InMaterial, float InX, float InY, float InEdge, const FacePoint& InFace = FacePoint()) const;
	void AddOverlay(MergeColor& InOut, float InX, float InY, int InPixelX, int InPixelY, float InEdge) const;

private:
	/** The rows of a wall's top in pattern units: close to the wanted depth, a whole number of them to a tile on screen. */
	float RowDepth(float InWanted) const;
	void FindTopBrickRow(float InV, int& OutRow, float& OutInRow) const;
	MergeColor Brick(float InU, float InV, float InX, float InY, float InEdge, const FacePoint& InFace) const;
	/** The wall detail at a point in texture units (channel 0 brick, 1 concrete, 2 wood), as a multiplier around 1. */
	float WallDetail(float InU, float InV, int InChannel) const;
	/** One wall-mask channel read at two unrelated scales, so neighbouring walls differ (the shader's plasterMask/concreteMask). */
	float WallMask(float InX, float InY, int InChannel, float InSecondScale, float InFirstShiftU, float InFirstShiftV, float InSecondShiftU, float InSecondShiftV) const;
	MergeColor Stone(float InU, float InV, float InX, float InY) const;
	MergeColor Wood(float InU, float InV, const FacePoint& InFace) const;
	MergeColor Bark(float InU, float InV, float InAcross, float InRadius, float InTone) const;
	MergeColor LogEnd(float InAcross, float InDown, float InRadius, int InColumn, int InRow) const;
	MergeColor Water(float InX, float InY) const;
	MergeColor Forest(float InX, float InY) const;
	MergeColor Dirt(float InX, float InY) const;
	MergeColor Road(float InX, float InY, float InEdge) const;

	const TileMergeSettings& Settings;
	std::uint32_t Seed;
	const MergeImage* Detail{ nullptr };
	const MergeImage* Masks{ nullptr };
};
} // namespace game::model
