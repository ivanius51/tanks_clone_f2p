#pragma once

#include <cstdint>

#include "model/tilemerge/TileMergeSettings.h"

namespace game::model
{
/** A color while it is being mixed, channels 0..255. */
struct MergeColor
{
	float R = 0.0f;
	float G = 0.0f;
	float B = 0.0f;
};

/** Where on a wall a pixel is: on the front face (Below texture units under the top edge at line Lip) or just above it. */
struct FacePoint
{
	bool bOnFace = false;
	bool bNearLip = false;
	float Below = 0.0f;
	float Lip = 0.0f;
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
	float Hash(int InX, int InY) const;
	float Noise(float InX, float InY) const;
	MergeColor Fill(MergeMaterial InMaterial, float InX, float InY, float InEdge, const FacePoint& InFace = FacePoint()) const;
	void AddOverlay(MergeColor& InOut, float InX, float InY, int InPixelX, int InPixelY, float InEdge) const;

private:
	/** The rows of a wall's top in pattern units: close to the wanted depth, a whole number of them to a tile on screen. */
	float RowDepth(float InWanted) const;
	void FindTopBrickRow(float InV, int& OutRow, float& OutInRow) const;
	MergeColor Brick(float InU, float InV, float InX, float InY, float InEdge, const FacePoint& InFace) const;
	MergeColor Stone(float InU, float InV) const;
	MergeColor Wood(float InU, float InV, const FacePoint& InFace) const;
	MergeColor Bark(float InU, float InV, float InAcross, float InRadius, float InTone) const;
	MergeColor LogEnd(float InAcross, float InDown, float InRadius, int InColumn, int InRow) const;
	MergeColor Water(float InX, float InY) const;
	MergeColor Forest(float InX, float InY) const;
	MergeColor Dirt(float InX, float InY) const;
	MergeColor Road(float InX, float InY, float InEdge) const;

	const TileMergeSettings& Settings;
	std::uint32_t Seed;
};
} // namespace game::model
