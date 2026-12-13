#include "model/tilemerge/MergeMaterialPainter.h"

#include <algorithm>
#include <cmath>

#include "model/tilemerge/TileMergeSettings.h"

namespace game::model
{
namespace
{
	constexpr float TextureUnits{ 64.0f };
	constexpr float RebarSpacing{ 32.0f };
	constexpr float CrownSize{ 0.2f };
	constexpr float PlasterEdgeWeight{ 0.5f };
	constexpr float PlasterNoiseWeight{ 0.62f };
	constexpr float PlasterReach{ 0.55f };
	constexpr float LogWidth{ 16.0f };
	constexpr float BrickWidth{ 32.0f };
	constexpr float FrontCourse{ 10.25f };
	constexpr float RopeHeight{ 27.0f };

	float Smooth(const float InT)
	{
		return InT * InT * (3.0f - 2.0f * InT);
	}

	float Clamp01(const float InValue)
	{
		return std::clamp(InValue, 0.0f, 1.0f);
	}

	int FloorToInt(const float InValue)
	{
		return static_cast<int>(std::floor(InValue));
	}
}

MergeMaterialPainter::MergeMaterialPainter(const TileMergeSettings& InSettings, const std::uint32_t InSeed)
	: Settings(InSettings)
	, Seed(InSeed)
{
}

float MergeMaterialPainter::Hash(const int InX, const int InY) const
{
	std::uint32_t Value{ static_cast<std::uint32_t>(InX) * 374761393u + static_cast<std::uint32_t>(InY) * 668265263u + Seed * 2246822519u };
	Value = (Value ^ (Value >> 13)) * 1274126177u;
	Value ^= Value >> 16;
	return static_cast<float>(Value) / 4294967296.0f;
}

float MergeMaterialPainter::Noise(const float InX, const float InY) const
{
	const int X{ FloorToInt(InX) };
	const int Y{ FloorToInt(InY) };
	const float FractionX{ Smooth(InX - static_cast<float>(X)) };
	const float FractionY{ Smooth(InY - static_cast<float>(Y)) };
	const float Top{ Hash(X, Y) * (1.0f - FractionX) + Hash(X + 1, Y) * FractionX };
	const float Bottom{ Hash(X, Y + 1) * (1.0f - FractionX) + Hash(X + 1, Y + 1) * FractionX };
	return Top * (1.0f - FractionY) + Bottom * FractionY;
}

float MergeMaterialPainter::RowDepth(const float InWanted) const
{
	const float Period{ TextureUnits / Settings.GetTopSquash() };
	return Period / std::max(std::floor(Period / InWanted + 0.5f), 1.0f);
}

// A whole number of equal rows per tile (as the GPU).
void MergeMaterialPainter::FindTopBrickRow(const float InV, int& OutRow, float& OutInRow) const
{
	const float Period{ TextureUnits / Settings.GetTopSquash() };
	const float Depth{ Period / std::max(std::floor(Period * Settings.GetBrickTopRows() / TextureUnits + 0.5f), 1.0f) };
	OutRow = FloorToInt(InV / Depth);
	OutInRow = InV - static_cast<float>(OutRow) * Depth;
}

float MergeImage::Sample(const float InU, const float InV, const int InChannel) const
{
	const float X{ (InU - std::floor(InU)) * static_cast<float>(Width) - 0.5f };
	const float Y{ (InV - std::floor(InV)) * static_cast<float>(Height) - 0.5f };
	const int X0{ FloorToInt(X) };
	const int Y0{ FloorToInt(Y) };
	const float Fx{ X - static_cast<float>(X0) };
	const float Fy{ Y - static_cast<float>(Y0) };
	const auto At = [this, InChannel](const int InX, const int InY)
	{
		const int Px = ((InX % Width) + Width) % Width;
		const int Py{ ((InY % Height) + Height) % Height };
		return static_cast<float>(Rgba[(static_cast<size_t>(Py) * static_cast<size_t>(Width) + static_cast<size_t>(Px)) * 4 + static_cast<size_t>(InChannel)]);
	};
	const float Top{ At(X0, Y0) + (At(X0 + 1, Y0) - At(X0, Y0)) * Fx };
	const float Bottom{ At(X0, Y0 + 1) + (At(X0 + 1, Y0 + 1) - At(X0, Y0 + 1)) * Fx };
	return (Top + (Bottom - Top) * Fy) / 255.0f;
}

void MergeMaterialPainter::SetWallImages(const MergeImage* InDetail, const MergeImage* InMasks)
{
	Detail = InDetail && !InDetail->IsEmpty() ? InDetail : nullptr;
	Masks = InMasks && !InMasks->IsEmpty() ? InMasks : nullptr;
}

float MergeMaterialPainter::WallDetail(const float InU, const float InV, const int InChannel) const
{
	const float Mix{ Settings.GetWallDetailMix() };
	if (!Detail || Mix <= 0.0f)
	{
		return 1.0f;
	}
	return 1.0f + (Detail->Sample(InU / 128.0f, InV / 128.0f, InChannel) * 2.0f - 1.0f) * Mix;
}

float MergeMaterialPainter::WallMask(const float InX, const float InY, const int InChannel, const float InSecondScale, const float InFirstShiftU, const float InFirstShiftV, const float InSecondShiftU, const float InSecondShiftV) const
{
	const float First{ Masks->Sample(InX * 0.25f + InFirstShiftU, InY * 0.25f + InFirstShiftV, InChannel) };
	const float Second{ Masks->Sample(InY * InSecondScale + InSecondShiftU, InX * InSecondScale + InSecondShiftV, InChannel) };
	return First * 0.55f + Second * 0.45f - 0.5f;
}

// Stretchers laid along the wall, five courses on the front, joints running over the edge.
MergeColor MergeMaterialPainter::Brick(const float InU, const float InV, const float InX, const float InY, const float InEdge, const FacePoint& InFace) const
{
	const float Width{ BrickWidth };
	int Row{ 0 };
	float InRow{ 0.0f };
	FindTopBrickRow(InV, Row, InRow);
	float Offset{ static_cast<float>(Row & 1) * BrickWidth * 0.5f };
	if (InFace.bOnFace)
	{
		const int Course{ FloorToInt(InFace.Below / FrontCourse) };
		int LipRow{ 0 };
		float Unused{ 0.0f };
		FindTopBrickRow(InFace.Lip - 1.0f, LipRow, Unused);
		InRow = InFace.Below - static_cast<float>(Course) * FrontCourse;
		Offset = static_cast<float>((LipRow + Course) & 1) * BrickWidth * 0.5f;
		Row = LipRow + Course * 7;
	}
	const int Column{ FloorToInt((InU + Offset) / Width) };
	const float InColumn{ InU + Offset - static_cast<float>(Column) * Width };
	const int PixelU{ FloorToInt(InU) };
	const int PixelV{ FloorToInt(InV) };
	MergeColor Color;
	if (InRow < 1.6f || InColumn < 1.6f)
	{
		const float Grain{ (Hash(PixelU, PixelV) - 0.5f) * 14.0f };
		Color = { 178.0f + Grain, 170.0f + Grain, 154.0f + Grain };
	}
	else
	{
		const float Tone{ 0.82f + Hash(Column, Row) * 0.34f };
		const float Grain{ (Hash(PixelU, PixelV) - 0.5f) * 18.0f + (Noise(InU * 0.15f, InV * 0.15f) - 0.5f) * 16.0f };
		const float Light{ InRow < 3.4f || InColumn < 3.2f ? 1.12f : (InColumn > Width - 2.0f ? 0.86f : 1.0f) };
		Color = { (150.0f * Tone + Grain) * Light, (72.0f * Tone + Grain * 0.5f) * Light, (50.0f * Tone + Grain * 0.4f) * Light };
		// the clay's own detail, from a different spot of the picture for every brick
		const float Clay{ WallDetail(InColumn + Hash(Column, Row) * 128.0f, InRow + Hash(Row + 3, Column + 11) * 128.0f, 0) };
		Color = { Color.R * Clay, Color.G * Clay, Color.B * Clay };
	}
	const float Plaster{ Settings.GetPlaster() };
	const float Shape{ Masks ? std::clamp(WallMask(InX, InY, 0, 0.17f, 0.0f, 0.0f, 0.37f, 0.61f) * 1.5f + 0.47f, 0.0f, 1.0f) : Noise(InX * 1.5f + 5.0f, InY * 1.5f + 2.0f) };
	const float Patch{ Shape * PlasterNoiseWeight + InEdge * PlasterEdgeWeight + (Noise(InX * 8.0f, InY * 8.0f) - 0.5f) * 0.12f };
	const float Limit{ 1.0f - Plaster * PlasterReach };
	if (Patch <= Limit)
	{
		return Color;
	}
	const float Speck{ (Noise(InX * 14.0f, InY * 14.0f) - 0.5f) * 26.0f };
	const float Rim{ Patch - Limit < 0.025f ? 0.72f : 1.0f };
	return { (206.0f + Speck) * Rim, (190.0f + Speck) * Rim, (168.0f + Speck) * Rim };
}

// Old reinforced concrete, the same formulas as the GPU shader.
MergeColor MergeMaterialPainter::Stone(const float InU, const float InV, const float InX, const float InY) const
{
	const float Grain{ (Hash(FloorToInt(InU), FloorToInt(InV)) - 0.5f) * 14.0f };
	const float Stain{ Noise(InU * 0.035f + 23.0f, InV * 0.035f + 41.0f) };
	const float Tone{ 0.86f + Stain * 0.26f };
	const float Surface{ WallDetail(InU, InV, 1) };
	MergeColor Color{ (166.0f * Tone + Grain) * Surface, (164.0f * Tone + Grain) * Surface, (156.0f * Tone + Grain) * Surface };
	if (Hash(FloorToInt(InU * 0.5f) + 7, FloorToInt(InV * 0.5f) + 3) > 0.955f)
	{
		Color = { Color.R * 0.72f, Color.G * 0.72f, Color.B * 0.72f };
	}
	const float Du{ std::fabs(InU - std::floor(InU / RebarSpacing) * RebarSpacing - RebarSpacing * 0.5f) };
	const float Dv{ std::fabs(InV - std::floor(InV / RebarSpacing) * RebarSpacing - RebarSpacing * 0.5f) };
	const float Bar{ std::min(Du, Dv) };
	const float Broken{ Masks ? std::clamp(WallMask(InX, InY, 1, 0.19f, 0.11f, 0.53f, 0.71f, 0.29f) * 1.5f + 0.5f, 0.0f, 1.0f) : Noise(InU * 0.045f, InV * 0.045f) };
	const float Damage{ Broken + (Noise(InU * 0.22f, InV * 0.22f) - 0.5f) * 0.3f - (1.0f - 0.55f * Settings.GetCracks()) };
	const float Reach{ 3.0f + Noise(InU * 0.17f + 5.0f, InV * 0.17f + 9.0f) * 10.0f };
	if (Damage <= 0.0f || Bar > Reach)
	{
		const float Bleed{ std::clamp(1.0f - Bar / 5.0f, 0.0f, 1.0f) * std::clamp(Damage * 6.0f + 0.8f, 0.0f, 1.0f) * 0.35f };
		return { Color.R + (128.0f - Color.R) * Bleed, Color.G + (94.0f - Color.G) * Bleed, Color.B + (68.0f - Color.B) * Bleed };
	}
	if (Bar < 2.2f)
	{
		const float Light{ Bar < 0.8f ? 1.35f : 1.0f };
		return { (112.0f + Grain * 1.6f) * Light, (62.0f + Grain * 1.6f) * Light, (38.0f + Grain * 1.6f) * Light };
	}
	if (Damage < 0.025f || Reach - Bar < 1.2f)
	{
		return { Color.R * 0.55f, Color.G * 0.55f, Color.B * 0.55f };
	}
	const float Shift{ (Noise(InU * 0.3f, InV * 0.3f) - 0.5f) * 3.0f };
	const float Kind{ Hash(FloorToInt((InU + Shift) / 4.0f) + 13, FloorToInt((InV + Shift) / 4.0f) + 29) };
	const MergeColor Pebble{ Kind < 0.35f ? MergeColor{ 72.0f, 76.0f, 84.0f } : (Kind < 0.6f ? MergeColor{ 104.0f, 102.0f, 98.0f } : (Kind < 0.68f ? MergeColor{ 134.0f, 98.0f, 78.0f } : MergeColor{ 128.0f, 122.0f, 110.0f })) };
	return { Pebble.R + Grain, Pebble.G + Grain, Pebble.B + Grain };
}

// A trunk seen from its side: round across, with bark grooves.
MergeColor MergeMaterialPainter::Bark(const float InU, const float InV, const float InAcross, const float InRadius, const float InTone) const
{
	const float Round{ std::sqrt(std::max(1.0f - InAcross * InAcross / (InRadius * InRadius), 0.0f)) };
	const float Streak{ (Noise(InU * 0.9f, InV * 0.07f) - 0.5f) * 46.0f };
	// fibres run down the trunk
	const float Light{ InTone * (0.5f + 0.55f * Round - 0.12f * InAcross / InRadius) * WallDetail(InU * 2.0f, InV * 0.1f, 2) };
	return { (128.0f + Streak) * Light, (82.0f + Streak) * Light, (46.0f + Streak) * Light };
}

// The sawn end of a log: rings, a split, bark around, bulging towards the light from the upper left.
MergeColor MergeMaterialPainter::LogEnd(const float InAcross, const float InDown, const float InRadius, const int InColumn, const int InRow) const
{
	const float Distance{ std::hypot(InAcross, InDown) };
	const float Tone{ 0.84f + Hash(InColumn + 3, InRow + 50) * 0.32f };
	const float Outer{ std::clamp((Distance / InRadius - 0.35f) / 0.65f, 0.0f, 1.0f) };
	const float Bump{ 1.0f + (InAcross * -0.6f + InDown * -0.8f) / InRadius * Outer * Outer * (3.0f - 2.0f * Outer) * 0.42f };
	if (Distance > InRadius - 1.4f)
	{
		const float Light{ Tone * Bump };
		return { 108.0f * Light, 68.0f * Light, 36.0f * Light };
	}
	const float Ring{ Distance / 2.1f + Noise(InAcross * 0.35f + static_cast<float>(InColumn), InDown * 0.35f + static_cast<float>(InRow)) * 0.35f };
	const bool bSplit{ std::fabs(std::sin((std::atan2(InDown, InAcross + 0.001f) - Hash(InColumn, InRow) * 6.28f) * 0.5f)) < 0.07f && Distance > 1.0f };
	// sawn grain read around the centre, so its fibres and checks run out from the pith; a different spot for every log
	const float Around{ (std::atan2(InDown, InAcross + 0.001f) / 6.2832f + 0.5f) * 128.0f };
	const float Grain{ 1.0f + (WallDetail(Around + static_cast<float>(InColumn) * 37.0f, Distance * 6.0f + static_cast<float>(InRow) * 37.0f, 2) - 1.0f) * 0.6f };
	const float Light{ Tone * Bump * (Ring - std::floor(Ring) < 0.3f ? 0.82f : 1.0f) * (bSplit ? 0.62f : 1.0f) * Grain };
	return { 204.0f * Light, 150.0f * Light, 90.0f * Light };
}

// Stacked logs: big ends with small ones in the gaps on top, the front row's trunks down the face under a nailed rope.
MergeColor MergeMaterialPainter::Wood(const float InU, const float InV, const FacePoint& InFace) const
{
	const int Column{ FloorToInt(InU / LogWidth) };
	const float Across{ InU - static_cast<float>(Column) * LogWidth - LogWidth * 0.5f };
	const int GapColumn{ FloorToInt((InU + 8.0f) / LogWidth) };
	const float GapAcross{ InU + 8.0f - static_cast<float>(GapColumn) * LogWidth - LogWidth * 0.5f };
	const auto Radius = [this](const int InColumn, const int InRow)
	{ return 6.5f + Hash(InColumn + 21, InRow + 4) * 1.4f; };
	const auto Small = [this](const int InColumn, const int InRow)
	{ return 2.8f + Hash(InColumn + 7, InRow + 91) * 1.8f; };
	if (InFace.bOnFace)
	{
		const int LipRow{ FloorToInt(InFace.Lip / RowDepth(LogWidth) + 0.5f) - 1 };
		const float Trunk{ Radius(Column, LipRow) };
		const float Tone{ 0.84f + Hash(Column + 3, LipRow + 50) * 0.32f };
		const float Filler{ Small(GapColumn, LipRow) };
		MergeColor Color{ 46.0f, 28.0f, 16.0f };
		if (std::fabs(Across) < Trunk)
		{
			Color = Bark(InU, InV, Across, Trunk, Tone);
		}
		else if (std::fabs(GapAcross) < Filler)
		{
			Color = Bark(InU, InV, GapAcross, Filler, Tone * 0.72f);
		}
		const float Rope{ InFace.Below - RopeHeight - 2.5f * std::sqrt(std::max(1.0f - Across * Across / 64.0f, 0.0f)) };
		if (std::fabs(Rope) < 3.0f)
		{
			const float Phase{ (InU + InFace.Below * 1.6f) / 4.5f };
			const float Light{ (Phase - std::floor(Phase) < 0.38f ? 0.7f : 1.0f) * (1.0f - 0.35f * (Rope + 3.0f) / 6.0f) };
			Color = { 190.0f * Light, 164.0f * Light, 112.0f * Light };
			if ((Column & 1) == 0 && std::hypot(Across, Rope) < 2.0f)
			{
				Color = Rope + Across < 0.0f ? MergeColor{ 196.0f, 198.0f, 205.0f } : MergeColor{ 92.0f, 94.0f, 104.0f };
			}
		}
		return Color;
	}
	const float Depth{ RowDepth(LogWidth) };
	const int Row{ FloorToInt(InV / Depth) };
	const float Down{ InV - (static_cast<float>(Row) + 0.5f) * Depth };
	const float Trunk{ Radius(Column, Row) };
	if (std::hypot(Across, Down) < Trunk)
	{
		return LogEnd(Across, Down, Trunk, Column, Row);
	}
	if (InFace.bNearLip && Down > 0.0f && std::fabs(Across) < Trunk)
	{
		return Bark(InU, InV, Across, Trunk, (0.84f + Hash(Column + 3, Row + 50) * 0.32f) * 0.72f);
	}
	const int GapRow{ FloorToInt(InV / Depth + 0.5f) };
	const float GapDown{ InV - static_cast<float>(GapRow) * Depth };
	const float Filler{ Small(GapColumn, GapRow) };
	if (!InFace.bNearLip && std::hypot(GapAcross, GapDown) < Filler)
	{
		return LogEnd(GapAcross, GapDown, Filler, GapColumn + 40, GapRow + 17);
	}
	return { 52.0f, 32.0f, 18.0f };
}

MergeColor MergeMaterialPainter::Water(const float InX, const float InY) const
{
	const float Depth{ Noise(InX * 2.2f, InY * 2.2f) };
	const float WarpX{ (Noise(InX * 6.0f + 3.0f, InY * 6.0f) - 0.5f) * 0.5f };
	const float WarpY{ (Noise(InX * 6.0f, InY * 6.0f + 7.0f) - 0.5f) * 0.5f };
	const float RidgeA{ 1.0f - std::fabs(Noise(InX * 9.0f + WarpX, InY * 9.0f + WarpY) * 2.0f - 1.0f) };
	const float RidgeB{ 1.0f - std::fabs(Noise(InX * 15.0f - WarpY, InY * 15.0f + WarpX) * 2.0f - 1.0f) };
	const float Glint{ std::pow(RidgeA, 9.0f) * 0.9f + std::pow(RidgeB, 12.0f) * 0.5f };
	const float Base{ 0.75f + Depth * 0.5f };
	return { 22.0f * Base + Glint * 200.0f, 98.0f * Base + Glint * 190.0f, 168.0f * Base + Glint * 70.0f };
}

MergeColor MergeMaterialPainter::Forest(const float InX, const float InY) const
{
	const float Scaled{ 1.0f / CrownSize };
	const float PointX{ InX * Scaled };
	const float PointY{ InY * Scaled };
	const int CellX{ FloorToInt(PointX) };
	const int CellY{ FloorToInt(PointY) };
	float Nearest{ 9.0f };
	float Second{ 9.0f };
	float Tone{ 0.0f };
	for (int OffsetY = -1; OffsetY <= 1; ++OffsetY)
	{
		for (int OffsetX = -1; OffsetX <= 1; ++OffsetX)
		{
			const int NeighbourX{ CellX + OffsetX };
			const int NeighbourY{ CellY + OffsetY };
			const float CenterX{ static_cast<float>(NeighbourX) + 0.2f + Hash(NeighbourX, NeighbourY + 31) * 0.6f };
			const float CenterY{ static_cast<float>(NeighbourY) + 0.2f + Hash(NeighbourX + 57, NeighbourY) * 0.6f };
			const float Distance{ std::hypot(PointX - CenterX, PointY - CenterY) };
			if (Distance < Nearest)
			{
				Second = Nearest;
				Nearest = Distance;
				Tone = Hash(NeighbourX + 11, NeighbourY + 5);
			}
			else if (Distance < Second)
			{
				Second = Distance;
			}
		}
	}
	const float Dome{ Clamp01(1.0f - Nearest * 1.15f) };
	const float Gap{ Clamp01((Second - Nearest) * 2.5f) };
	const float Light{ (0.55f + 0.7f * Dome) * (0.45f + 0.55f * Gap) * (0.8f + 0.4f * Tone) };
	const float Leaf{ (Noise(InX * 60.0f, InY * 60.0f) - 0.5f) * 0.18f };
	return { (40.0f + 40.0f * Tone) * (Light + Leaf), (112.0f + 50.0f * Tone) * (Light + Leaf), (38.0f + 22.0f * Tone) * (Light + Leaf) };
}

MergeColor MergeMaterialPainter::Dirt(const float InX, const float InY) const
{
	const float Large{ Noise(InX * 3.0f, InY * 3.0f) };
	const float Small{ Noise(InX * 18.0f, InY * 18.0f) };
	const float Grit{ Hash(FloorToInt(InX * TextureUnits), FloorToInt(InY * TextureUnits)) };
	const float Streak{ Noise(InX * 5.0f + Noise(InX * 11.0f, InY * 11.0f) * 2.0f, InY * 22.0f) };
	float Shade{ 0.72f + Large * 0.4f + (Small - 0.5f) * 0.28f + (Grit - 0.5f) * 0.12f };
	MergeColor Color{ 150.0f * Shade, 86.0f * Shade, 62.0f * Shade };
	if (Streak > 0.7f)
	{
		Color = { Color.R * 1.18f, Color.G * 1.14f, Color.B * 1.1f };
	}
	const float Puddle{ Noise(InX * 4.0f + 40.0f, InY * 4.0f + 40.0f) };
	if (Puddle > 0.68f)
	{
		const float Wet{ Clamp01((Puddle - 0.68f) * 6.0f) * 0.35f };
		Color = { Color.R + (176.0f - Color.R) * Wet, Color.G + (118.0f - Color.G) * Wet, Color.B + (104.0f - Color.B) * Wet };
	}
	const float Blade{ Noise(InX * 30.0f + 90.0f, InY * 30.0f) };
	if (Blade > 0.84f && Large < 0.42f)
	{
		Color = { 110.0f, 160.0f, 50.0f };
	}
	return Color;
}

MergeColor MergeMaterialPainter::Road(const float InX, const float InY, const float InEdge) const
{
	const float Grain{ (Hash(FloorToInt(InX * TextureUnits), FloorToInt(InY * TextureUnits)) - 0.5f) * 26.0f };
	const float Patch{ (Noise(InX * 4.0f, InY * 4.0f) - 0.5f) * 16.0f };
	const float Base{ 62.0f + Grain + Patch };
	if (InEdge > 0.8f && InEdge < 0.9f && Noise(InX * 25.0f, InY * 25.0f) > 0.12f)
	{
		return { 214.0f + Grain, 214.0f + Grain, 208.0f + Grain };
	}
	return { Base, Base + 1.0f, Base + 2.0f };
}

MergeColor MergeMaterialPainter::Fill(const EMergeMaterial InMaterial, const float InX, const float InY, const float InEdge, const FacePoint& InFace) const
{
	const float U{ InX * TextureUnits };
	const float V{ InY * TextureUnits };
	switch (InMaterial)
	{
	case EMergeMaterial::Brick:
		return Brick(U, V, InX, InY, InEdge, InFace);
	case EMergeMaterial::Stone:
		return Stone(U, V, InX, InY);
	case EMergeMaterial::Wood:
		return Wood(U, V, InFace);
	case EMergeMaterial::Water:
		return Water(InX, InY);
	case EMergeMaterial::Forest:
		return Forest(InX, InY);
	case EMergeMaterial::Dirt:
		return Dirt(InX, InY);
	case EMergeMaterial::Road:
		return Road(InX, InY, InEdge);
	case EMergeMaterial::Count:
		break;
	}
	return {};
}

void MergeMaterialPainter::AddOverlay(MergeColor& InOut, const float InX, const float InY, const int InPixelX, const int InPixelY, const float InEdge) const
{
	const float Amount{ Settings.GetOverlayAmount() };
	if (Amount <= 0.0f)
	{
		return;
	}
	const float Cluster{ Noise(InX * 1.3f + 3.0f, InY * 1.3f + 9.0f) };
	const float Chance{ Amount * (0.35f + 1.3f * Cluster) + InEdge * 0.05f };
	if (Hash(InPixelX / 2, InPixelY / 2) >= Chance)
	{
		return;
	}
	const float Strength{ 0.3f + 0.25f * Hash(InPixelX, InPixelY) };
	const std::array<std::uint8_t, 3>& Color{ Settings.GetOverlayColor() };
	InOut.R += (static_cast<float>(Color[0]) - InOut.R) * Strength;
	InOut.G += (static_cast<float>(Color[1]) - InOut.G) * Strength;
	InOut.B += (static_cast<float>(Color[2]) - InOut.B) * Strength;
}
} // namespace game::model
