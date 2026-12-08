#include "model/tilemerge/TileMergeBaker.h"

#include <algorithm>
#include <cmath>
#include <type_traits>

#include "model/tilemerge/MergeFieldCache.h"

namespace game::model
{
namespace
{
constexpr float TextureUnits = 64.0f;
constexpr float RebarSpacing = 32.0f;
constexpr float EdgeBand = 0.35f;
constexpr float SoftEdge = 0.03f;
constexpr float JitterRange = 0.9f;
constexpr float CrownSize = 0.2f;
constexpr int FaceSearchSteps = 5;
constexpr float LipEnd = 0.06f;
constexpr float LipShade = 1.2f;
constexpr float FaceTopShade = 0.7f;
constexpr float FaceBottomShade = 0.48f;
constexpr float FaceFootStart = 0.9f;
constexpr float FaceFootShade = 0.26f;
constexpr float WallTopShade = 1.1f;
constexpr int ShadowTaps = 20;
constexpr float EdgeLightPixels = 2.0f;
constexpr float JitterFrequency = 3.1f;
constexpr float RimShade = 0.18f;
constexpr float RimDepth = 0.1f;
constexpr float PlasterEdgeWeight = 0.5f;
constexpr float PlasterNoiseWeight = 0.62f;
constexpr float PlasterReach = 0.55f;
constexpr float LogWidth = 16.0f;
constexpr float CourseHeight = 16.0f;
constexpr float BrickWidth = 32.0f;
constexpr float BrickDepth = 32.0f;
constexpr float FrontCourse = 10.25f;
constexpr float RopeHeight = 27.0f;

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

TileMergeBaker::TileMergeBaker(const TileMergeSettings& InSettings, const std::uint32_t InSeed, const int InSubdivision)
	: Settings(InSettings)
	, Seed(InSeed)
	, CoverageThreshold(InSettings.ResolveThreshold(InSeed))
	, Subdivision(std::max(InSubdivision, 1))
{
}

void TileMergeBaker::SetSeed(const std::uint32_t InSeed)
{
	Seed = InSeed;
	CoverageThreshold = Settings.ResolveThreshold(InSeed);
}

float TileMergeBaker::Hash(const int InX, const int InY) const
{
	std::uint32_t Value = static_cast<std::uint32_t>(InX) * 374761393u + static_cast<std::uint32_t>(InY) * 668265263u + Seed * 2246822519u;
	Value = (Value ^ (Value >> 13)) * 1274126177u;
	Value ^= Value >> 16;
	return static_cast<float>(Value) / 4294967296.0f;
}

float TileMergeBaker::Noise(const float InX, const float InY) const
{
	const int X = FloorToInt(InX);
	const int Y = FloorToInt(InY);
	const float FractionX = Smooth(InX - static_cast<float>(X));
	const float FractionY = Smooth(InY - static_cast<float>(Y));
	const float Top = Hash(X, Y) * (1.0f - FractionX) + Hash(X + 1, Y) * FractionX;
	const float Bottom = Hash(X, Y + 1) * (1.0f - FractionX) + Hash(X + 1, Y + 1) * FractionX;
	return Top * (1.0f - FractionY) + Bottom * FractionY;
}

float TileMergeBaker::RowDepth(const float InWanted) const
{
	const float Period = TextureUnits / Settings.GetTopSquash();
	return Period / std::max(std::floor(Period / InWanted + 0.5f), 1.0f);
}

// Stretchers laid along the wall, five courses on the front, joints running over the edge (as the GPU).
TileMergeBaker::Rgb TileMergeBaker::Brick(const float InU, const float InV, const float InX, const float InY, const float InEdge, const FacePoint& InFace) const
{
	const float Width = BrickWidth;
	const float Depth = RowDepth(BrickDepth);
	int Row = FloorToInt(InV / Depth);
	float InRow = InV - static_cast<float>(Row) * Depth;
	float Offset = static_cast<float>(Row & 1) * BrickWidth * 0.5f;
	if (InFace.bOnFace)
	{
		const int Course = FloorToInt(InFace.Below / FrontCourse);
		InRow = InFace.Below - static_cast<float>(Course) * FrontCourse;
		const int LipRow = FloorToInt(InFace.Lip / Depth + 0.5f) - 1;
		Offset = static_cast<float>((LipRow + Course) & 1) * BrickWidth * 0.5f;
		Row = LipRow + Course * 7;
	}
	const int Column = FloorToInt((InU + Offset) / Width);
	const float InColumn = InU + Offset - static_cast<float>(Column) * Width;
	const int PixelU = FloorToInt(InU);
	const int PixelV = FloorToInt(InV);
	Rgb Color;
	if (InRow < 1.6f || InColumn < 1.6f)
	{
		const float Grain = (Hash(PixelU, PixelV) - 0.5f) * 14.0f;
		Color = { 178.0f + Grain, 170.0f + Grain, 154.0f + Grain };
	}
	else
	{
		const float Tone = 0.82f + Hash(Column, Row) * 0.34f;
		const float Grain = (Hash(PixelU, PixelV) - 0.5f) * 18.0f + (Noise(InU * 0.15f, InV * 0.15f) - 0.5f) * 16.0f;
		const float Light = InRow < 3.4f || InColumn < 3.2f ? 1.12f : (InColumn > Width - 2.0f ? 0.86f : 1.0f);
		Color = { (150.0f * Tone + Grain) * Light, (72.0f * Tone + Grain * 0.5f) * Light, (50.0f * Tone + Grain * 0.4f) * Light };
	}
	const float Plaster = Settings.GetPlaster();
	const float Patch = Noise(InX * 1.5f + 5.0f, InY * 1.5f + 2.0f) * PlasterNoiseWeight + InEdge * PlasterEdgeWeight + (Noise(InX * 8.0f, InY * 8.0f) - 0.5f) * 0.12f;
	const float Limit = 1.0f - Plaster * PlasterReach;
	if (Patch <= Limit)
	{
		return Color;
	}
	const float Speck = (Noise(InX * 14.0f, InY * 14.0f) - 0.5f) * 26.0f;
	const float Rim = Patch - Limit < 0.025f ? 0.72f : 1.0f;
	return { (206.0f + Speck) * Rim, (190.0f + Speck) * Rim, (168.0f + Speck) * Rim };
}

// Old reinforced concrete, the same formulas as the GPU shader.
TileMergeBaker::Rgb TileMergeBaker::Stone(const float InU, const float InV, const float, const float) const
{
	const float Grain = (Hash(FloorToInt(InU), FloorToInt(InV)) - 0.5f) * 14.0f;
	const float Stain = Noise(InU * 0.035f + 23.0f, InV * 0.035f + 41.0f);
	const float Tone = 0.86f + Stain * 0.26f;
	Rgb Color{ 166.0f * Tone + Grain, 164.0f * Tone + Grain, 156.0f * Tone + Grain };
	if (Hash(FloorToInt(InU * 0.5f) + 7, FloorToInt(InV * 0.5f) + 3) > 0.955f)
	{
		Color = { Color.R * 0.72f, Color.G * 0.72f, Color.B * 0.72f };
	}
	const float Du = std::fabs(InU - std::floor(InU / RebarSpacing) * RebarSpacing - RebarSpacing * 0.5f);
	const float Dv = std::fabs(InV - std::floor(InV / RebarSpacing) * RebarSpacing - RebarSpacing * 0.5f);
	const float Bar = std::min(Du, Dv);
	const float Damage = Noise(InU * 0.045f, InV * 0.045f) + (Noise(InU * 0.22f, InV * 0.22f) - 0.5f) * 0.3f - (1.0f - 0.55f * Settings.GetCracks());
	const float Reach = 3.0f + Noise(InU * 0.17f + 5.0f, InV * 0.17f + 9.0f) * 10.0f;
	if (Damage <= 0.0f || Bar > Reach)
	{
		const float Bleed = std::clamp(1.0f - Bar / 5.0f, 0.0f, 1.0f) * std::clamp(Damage * 6.0f + 0.8f, 0.0f, 1.0f) * 0.35f;
		return { Color.R + (128.0f - Color.R) * Bleed, Color.G + (94.0f - Color.G) * Bleed, Color.B + (68.0f - Color.B) * Bleed };
	}
	if (Bar < 2.2f)
	{
		const float Light = Bar < 0.8f ? 1.35f : 1.0f;
		return { (112.0f + Grain * 1.6f) * Light, (62.0f + Grain * 1.6f) * Light, (38.0f + Grain * 1.6f) * Light };
	}
	if (Damage < 0.025f || Reach - Bar < 1.2f)
	{
		return { Color.R * 0.55f, Color.G * 0.55f, Color.B * 0.55f };
	}
	const float Shift = (Noise(InU * 0.3f, InV * 0.3f) - 0.5f) * 3.0f;
	const float Kind = Hash(FloorToInt((InU + Shift) / 4.0f) + 13, FloorToInt((InV + Shift) / 4.0f) + 29);
	const Rgb Pebble = Kind < 0.35f ? Rgb{ 72.0f, 76.0f, 84.0f } : (Kind < 0.6f ? Rgb{ 104.0f, 102.0f, 98.0f } : (Kind < 0.68f ? Rgb{ 134.0f, 98.0f, 78.0f } : Rgb{ 128.0f, 122.0f, 110.0f }));
	return { Pebble.R + Grain, Pebble.G + Grain, Pebble.B + Grain };
}

// A trunk seen from its side: round across, with bark grooves.
TileMergeBaker::Rgb TileMergeBaker::Bark(const float InU, const float InV, const float InAcross, const float InRadius, const float InTone) const
{
	const float Round = std::sqrt(std::max(1.0f - InAcross * InAcross / (InRadius * InRadius), 0.0f));
	const float Streak = (Noise(InU * 0.9f, InV * 0.07f) - 0.5f) * 46.0f;
	const float Light = InTone * (0.5f + 0.55f * Round - 0.12f * InAcross / InRadius);
	return { (128.0f + Streak) * Light, (82.0f + Streak) * Light, (46.0f + Streak) * Light };
}

// The sawn end of a log: rings, a split, bark around, bulging towards the light from the upper left.
TileMergeBaker::Rgb TileMergeBaker::LogEnd(const float InAcross, const float InDown, const float InRadius, const int InColumn, const int InRow) const
{
	const float Distance = std::hypot(InAcross, InDown);
	const float Tone = 0.84f + Hash(InColumn + 3, InRow + 50) * 0.32f;
	const float Outer = std::clamp((Distance / InRadius - 0.35f) / 0.65f, 0.0f, 1.0f);
	const float Bump = 1.0f + (InAcross * -0.6f + InDown * -0.8f) / InRadius * Outer * Outer * (3.0f - 2.0f * Outer) * 0.42f;
	if (Distance > InRadius - 1.4f)
	{
		const float Light = Tone * Bump;
		return { 108.0f * Light, 68.0f * Light, 36.0f * Light };
	}
	const float Ring = Distance / 2.1f + Noise(InAcross * 0.35f + static_cast<float>(InColumn), InDown * 0.35f + static_cast<float>(InRow)) * 0.35f;
	const bool bSplit = std::fabs(std::sin((std::atan2(InDown, InAcross + 0.001f) - Hash(InColumn, InRow) * 6.28f) * 0.5f)) < 0.07f && Distance > 1.0f;
	const float Light = Tone * Bump * (Ring - std::floor(Ring) < 0.3f ? 0.82f : 1.0f) * (bSplit ? 0.62f : 1.0f);
	return { 204.0f * Light, 150.0f * Light, 90.0f * Light };
}

// Stacked logs: big ends with small ones in the gaps on top, the front row's trunks down the face under a nailed rope.
TileMergeBaker::Rgb TileMergeBaker::Wood(const float InU, const float InV, const FacePoint& InFace) const
{
	const int Column = FloorToInt(InU / LogWidth);
	const float Across = InU - static_cast<float>(Column) * LogWidth - LogWidth * 0.5f;
	const int GapColumn = FloorToInt((InU + 8.0f) / LogWidth);
	const float GapAcross = InU + 8.0f - static_cast<float>(GapColumn) * LogWidth - LogWidth * 0.5f;
	const auto Radius = [this](const int InColumn, const int InRow) { return 6.5f + Hash(InColumn + 21, InRow + 4) * 1.4f; };
	const auto Small = [this](const int InColumn, const int InRow) { return 2.8f + Hash(InColumn + 7, InRow + 91) * 1.8f; };
	if (InFace.bOnFace)
	{
		const int LipRow = FloorToInt(InFace.Lip / RowDepth(LogWidth) + 0.5f) - 1;
		const float Trunk = Radius(Column, LipRow);
		const float Tone = 0.84f + Hash(Column + 3, LipRow + 50) * 0.32f;
		const float Filler = Small(GapColumn, LipRow);
		Rgb Color{ 46.0f, 28.0f, 16.0f };
		if (std::fabs(Across) < Trunk)
		{
			Color = Bark(InU, InV, Across, Trunk, Tone);
		}
		else if (std::fabs(GapAcross) < Filler)
		{
			Color = Bark(InU, InV, GapAcross, Filler, Tone * 0.72f);
		}
		const float Rope = InFace.Below - RopeHeight - 2.5f * std::sqrt(std::max(1.0f - Across * Across / 64.0f, 0.0f));
		if (std::fabs(Rope) < 3.0f)
		{
			const float Phase = (InU + InFace.Below * 1.6f) / 4.5f;
			const float Light = (Phase - std::floor(Phase) < 0.38f ? 0.7f : 1.0f) * (1.0f - 0.35f * (Rope + 3.0f) / 6.0f);
			Color = { 190.0f * Light, 164.0f * Light, 112.0f * Light };
			if ((Column & 1) == 0 && std::hypot(Across, Rope) < 2.0f)
			{
				Color = Rope + Across < 0.0f ? Rgb{ 196.0f, 198.0f, 205.0f } : Rgb{ 92.0f, 94.0f, 104.0f };
			}
		}
		return Color;
	}
	const float Depth = RowDepth(LogWidth);
	const int Row = FloorToInt(InV / Depth);
	const float Down = InV - (static_cast<float>(Row) + 0.5f) * Depth;
	const float Trunk = Radius(Column, Row);
	if (std::hypot(Across, Down) < Trunk)
	{
		return LogEnd(Across, Down, Trunk, Column, Row);
	}
	if (InFace.bNearLip && Down > 0.0f && std::fabs(Across) < Trunk)
	{
		return Bark(InU, InV, Across, Trunk, (0.84f + Hash(Column + 3, Row + 50) * 0.32f) * 0.72f);
	}
	const int GapRow = FloorToInt(InV / Depth + 0.5f);
	const float GapDown = InV - static_cast<float>(GapRow) * Depth;
	const float Filler = Small(GapColumn, GapRow);
	if (!InFace.bNearLip && std::hypot(GapAcross, GapDown) < Filler)
	{
		return LogEnd(GapAcross, GapDown, Filler, GapColumn + 40, GapRow + 17);
	}
	return { 52.0f, 32.0f, 18.0f };
}

TileMergeBaker::Rgb TileMergeBaker::Water(const float InX, const float InY) const
{
	const float Depth = Noise(InX * 2.2f, InY * 2.2f);
	const float WarpX = (Noise(InX * 6.0f + 3.0f, InY * 6.0f) - 0.5f) * 0.5f;
	const float WarpY = (Noise(InX * 6.0f, InY * 6.0f + 7.0f) - 0.5f) * 0.5f;
	const float RidgeA = 1.0f - std::fabs(Noise(InX * 9.0f + WarpX, InY * 9.0f + WarpY) * 2.0f - 1.0f);
	const float RidgeB = 1.0f - std::fabs(Noise(InX * 15.0f - WarpY, InY * 15.0f + WarpX) * 2.0f - 1.0f);
	const float Glint = std::pow(RidgeA, 9.0f) * 0.9f + std::pow(RidgeB, 12.0f) * 0.5f;
	const float Base = 0.75f + Depth * 0.5f;
	return { 22.0f * Base + Glint * 200.0f, 98.0f * Base + Glint * 190.0f, 168.0f * Base + Glint * 70.0f };
}

TileMergeBaker::Rgb TileMergeBaker::Forest(const float InX, const float InY) const
{
	const float Scaled = 1.0f / CrownSize;
	const float PointX = InX * Scaled;
	const float PointY = InY * Scaled;
	const int CellX = FloorToInt(PointX);
	const int CellY = FloorToInt(PointY);
	float Nearest = 9.0f;
	float Second = 9.0f;
	float Tone = 0.0f;
	for (int OffsetY = -1; OffsetY <= 1; ++OffsetY)
	{
		for (int OffsetX = -1; OffsetX <= 1; ++OffsetX)
		{
			const int NeighbourX = CellX + OffsetX;
			const int NeighbourY = CellY + OffsetY;
			const float CenterX = static_cast<float>(NeighbourX) + 0.2f + Hash(NeighbourX, NeighbourY + 31) * 0.6f;
			const float CenterY = static_cast<float>(NeighbourY) + 0.2f + Hash(NeighbourX + 57, NeighbourY) * 0.6f;
			const float Distance = std::hypot(PointX - CenterX, PointY - CenterY);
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
	const float Dome = Clamp01(1.0f - Nearest * 1.15f);
	const float Gap = Clamp01((Second - Nearest) * 2.5f);
	const float Light = (0.55f + 0.7f * Dome) * (0.45f + 0.55f * Gap) * (0.8f + 0.4f * Tone);
	const float Leaf = (Noise(InX * 60.0f, InY * 60.0f) - 0.5f) * 0.18f;
	return { (40.0f + 40.0f * Tone) * (Light + Leaf), (112.0f + 50.0f * Tone) * (Light + Leaf), (38.0f + 22.0f * Tone) * (Light + Leaf) };
}

TileMergeBaker::Rgb TileMergeBaker::Dirt(const float InX, const float InY) const
{
	const float Large = Noise(InX * 3.0f, InY * 3.0f);
	const float Small = Noise(InX * 18.0f, InY * 18.0f);
	const float Grit = Hash(FloorToInt(InX * TextureUnits), FloorToInt(InY * TextureUnits));
	const float Streak = Noise(InX * 5.0f + Noise(InX * 11.0f, InY * 11.0f) * 2.0f, InY * 22.0f);
	float Shade = 0.72f + Large * 0.4f + (Small - 0.5f) * 0.28f + (Grit - 0.5f) * 0.12f;
	Rgb Color{ 150.0f * Shade, 86.0f * Shade, 62.0f * Shade };
	if (Streak > 0.7f)
	{
		Color = { Color.R * 1.18f, Color.G * 1.14f, Color.B * 1.1f };
	}
	const float Puddle = Noise(InX * 4.0f + 40.0f, InY * 4.0f + 40.0f);
	if (Puddle > 0.68f)
	{
		const float Wet = Clamp01((Puddle - 0.68f) * 6.0f) * 0.35f;
		Color = { Color.R + (176.0f - Color.R) * Wet, Color.G + (118.0f - Color.G) * Wet, Color.B + (104.0f - Color.B) * Wet };
	}
	const float Blade = Noise(InX * 30.0f + 90.0f, InY * 30.0f);
	if (Blade > 0.84f && Large < 0.42f)
	{
		Color = { 110.0f, 160.0f, 50.0f };
	}
	return Color;
}

TileMergeBaker::Rgb TileMergeBaker::Road(const float InX, const float InY, const float InEdge) const
{
	const float Grain = (Hash(FloorToInt(InX * TextureUnits), FloorToInt(InY * TextureUnits)) - 0.5f) * 26.0f;
	const float Patch = (Noise(InX * 4.0f, InY * 4.0f) - 0.5f) * 16.0f;
	const float Base = 62.0f + Grain + Patch;
	if (InEdge > 0.8f && InEdge < 0.9f && Noise(InX * 25.0f, InY * 25.0f) > 0.12f)
	{
		return { 214.0f + Grain, 214.0f + Grain, 208.0f + Grain };
	}
	return { Base, Base + 1.0f, Base + 2.0f };
}

TileMergeBaker::Rgb TileMergeBaker::Fill(const MergeMaterial InMaterial, const float InX, const float InY, const float InEdge, const FacePoint& InFace) const
{
	const float U = InX * TextureUnits;
	const float V = InY * TextureUnits;
	switch (InMaterial)
	{
	case MergeMaterial::Brick: return Brick(U, V, InX, InY, InEdge, InFace);
	case MergeMaterial::Stone: return Stone(U, V, InX, InY);
	case MergeMaterial::Wood: return Wood(U, V, InFace);
	case MergeMaterial::Water: return Water(InX, InY);
	case MergeMaterial::Forest: return Forest(InX, InY);
	case MergeMaterial::Dirt: return Dirt(InX, InY);
	case MergeMaterial::Road: return Road(InX, InY, InEdge);
	}
	return {};
}

void TileMergeBaker::AddOverlay(Rgb& InOut, const float InX, const float InY, const int InPixelX, const int InPixelY, const float InEdge) const
{
	const float Amount = Settings.GetOverlayAmount();
	if (Amount <= 0.0f)
	{
		return;
	}
	const float Cluster = Noise(InX * 1.3f + 3.0f, InY * 1.3f + 9.0f);
	const float Chance = Amount * (0.35f + 1.3f * Cluster) + InEdge * 0.05f;
	if (Hash(InPixelX / 2, InPixelY / 2) >= Chance)
	{
		return;
	}
	const float Strength = 0.3f + 0.25f * Hash(InPixelX, InPixelY);
	const std::array<std::uint8_t, 3>& Color = Settings.GetOverlayColor();
	InOut.R += (static_cast<float>(Color[0]) - InOut.R) * Strength;
	InOut.G += (static_cast<float>(Color[1]) - InOut.G) * Strength;
	InOut.B += (static_cast<float>(Color[2]) - InOut.B) * Strength;
}

void TileMergeBaker::Bake(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* const OutRgba) const
{
	BakeWith(InField, InChunk, OutRgba);
}

void TileMergeBaker::BakeShadow(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* const OutRgba) const
{
	BakeShadowWith(InField, InChunk, OutRgba);
}

int TileMergeBaker::ComputeReachCells() const
{
	const float ReachPixels = std::max({ Settings.GetSideFacePx(), Settings.GetRisePx(), EdgeLightPixels, std::fabs(Settings.GetShadowOffsetPx()), std::fabs(Settings.GetShadowLengthPx()) });
	return static_cast<int>(std::ceil(ReachPixels / TextureUnits * static_cast<float>(Subdivision))) + 3;
}

template <typename TSampler>
void TileMergeBaker::BakeWith(const TSampler& InField, const MergeChunk& InChunk, std::uint8_t* const OutRgba) const
{
	const float Threshold = CoverageThreshold;
	const float CellPixels = static_cast<float>(InChunk.CellPixels);
	const int Width = InChunk.GetWidth();
	const int Height = InChunk.GetHeight();
	const float Rise = Settings.GetRisePx() / TextureUnits * static_cast<float>(Subdivision);
	for (int Y = 0; Y < Height; ++Y)
	{
		for (int X = 0; X < Width; ++X)
		{
			std::uint8_t* const Pixel = OutRgba + (static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4;
			const float MapX = static_cast<float>(InChunk.FirstColumn) + (static_cast<float>(X - InChunk.PadPixels) + 0.5f) / CellPixels;
			const float MapY = static_cast<float>(InChunk.FirstRow) + (static_cast<float>(Y - InChunk.PadPixels) + 0.5f) / CellPixels;
			if constexpr (std::is_same_v<TSampler, MergeFieldCache>)
			{
				if (InField.IsClearlyEmpty(MapX, MapY, Settings) && (Rise <= 0.0f || InField.IsClearlyEmpty(MapX, MapY + Rise, Settings)))
				{
					Pixel[0] = Pixel[1] = Pixel[2] = Pixel[3] = 0;
					continue;
				}
			}
			const float JitterX = (Noise(MapX * JitterFrequency, MapY * JitterFrequency) - 0.5f) * JitterRange;
			const float JitterY = (Noise(MapX * JitterFrequency + 17.0f, MapY * JitterFrequency + 5.0f) - 0.5f) * JitterRange;
			// a wall pixel above its tile is painted from the tile it stands on
			const bool bRisen = Rise > 0.0f && InField.GetCoverage(MapX, MapY + Rise, Settings.GetRoundness()) > InField.GetCoverage(MapX, MapY, Settings.GetRoundness()) + 0.001f;
			const float FootY = bRisen ? MapY + Rise : MapY;
			const MergeSample Sample = InField.Sample(MapX, FootY, JitterX, JitterY, Settings);
			if (!Sample.bInside)
			{
				Pixel[0] = Pixel[1] = Pixel[2] = Pixel[3] = 0;
				continue;
			}
			const float Depth = Sample.Coverage - Threshold;
			const float Edge = Clamp01(1.0f - Depth / EdgeBand);
			const float TileX = MapX / static_cast<float>(Subdivision);
			const float TileY = MapY / static_cast<float>(Subdivision);
			// the top of a wall is seen at a slant: its pattern is shortened up the screen
			const float TopY = IsFloorMaterial(Sample.Material) ? TileY : (TileY + Settings.GetSideFacePx() / TextureUnits) / Settings.GetTopSquash();
			Rgb Color = Fill(Sample.Material, TileX, TopY, Edge);
			if (!IsFloorMaterial(Sample.Material))
			{
				const float Position = FacePosition(InField, MapX, MapY);
				const bool bLogs = Sample.Material == MergeMaterial::Wood;
				if (Position >= LipEnd || (bLogs && Position >= 0.0f))
				{
					// the side continues the top over the edge on the same columns
					FacePoint Point;
					Point.bOnFace = true;
					const float OnScreen = Position * Settings.GetSideFacePx();
					Point.Below = OnScreen / Settings.GetFrontSquash();
					Point.Lip = TopY * TextureUnits - OnScreen / Settings.GetTopSquash();
					const float Course = Sample.Material == MergeMaterial::Stone
						? (std::floor((Point.Lip + CourseHeight * 0.5f) / CourseHeight) - 1.0f) * CourseHeight + Point.Below
						: TopY * TextureUnits;
					Color = Fill(Sample.Material, TileX, Course / TextureUnits, Edge, Point);
				}
				else if (bLogs && Settings.IsSideView()
					&& InField.GetCoverage(MapX, MapY + (Settings.GetSideFacePx() + LogWidth * 0.5f * Settings.GetTopSquash()) / TextureUnits * static_cast<float>(Subdivision), Settings.GetRoundness()) < CoverageThreshold)
				{
					FacePoint Point;
					Point.bNearLip = true;
					Color = Fill(Sample.Material, TileX, TopY, Edge, Point);
				}
				const float Lit = Position >= 0.0f ? FaceShade(bLogs ? std::max(Position, LipEnd) : Position) : (Settings.IsSideView() ? WallTopShade : 1.0f);
				const float Face = Lit * EdgeLightShade(InField, MapX, FootY);
				Color = { Color.R * Face, Color.G * Face, Color.B * Face };
			}
			const float Rim = 1.0f - RimShade + RimShade * Clamp01(Depth / RimDepth);
			Color = { Color.R * Rim, Color.G * Rim, Color.B * Rim };
			if (IsFloorMaterial(Sample.Material))
			{
				const FloorSeasonTint& Season = Settings.GetSeasonTint(Sample.Material);
				if (!Season.IsIdentity())
				{
					const float Patch = Season.Amount * (0.4f + 1.2f * Noise(TileX * 3.0f + 17.0f, TileY * 3.0f + 5.0f));
					Color = { Color.R * Season.Mul[0] / 255.0f, Color.G * Season.Mul[1] / 255.0f, Color.B * Season.Mul[2] / 255.0f };
					Color = { Color.R + (Season.Mix[0] - Color.R) * Patch, Color.G + (Season.Mix[1] - Color.G) * Patch, Color.B + (Season.Mix[2] - Color.B) * Patch };
				}
			}
			AddOverlay(Color, TileX, TileY, FloorToInt(TileX * TextureUnits), FloorToInt(TileY * TextureUnits), Edge);
			Pixel[0] = static_cast<std::uint8_t>(std::clamp(Color.R, 0.0f, 255.0f));
			Pixel[1] = static_cast<std::uint8_t>(std::clamp(Color.G, 0.0f, 255.0f));
			Pixel[2] = static_cast<std::uint8_t>(std::clamp(Color.B, 0.0f, 255.0f));
			Pixel[3] = static_cast<std::uint8_t>(255.0f * Clamp01((Depth + SoftEdge) / SoftEdge));
		}
	}
}

template <typename TSampler>
float TileMergeBaker::EdgeLightShade(const TSampler& InField, const float InX, const float InY) const
{
	const float Light = Settings.GetEdgeLight();
	const float Dark = Settings.GetEdgeDark();
	if (Light <= 0.0f && Dark <= 0.0f)
	{
		return 1.0f;
	}
	const float Threshold = CoverageThreshold;
	const float Round = Settings.GetRoundness();
	const float Step = Settings.GetEdgeLightPx() / TextureUnits * static_cast<float>(Subdivision);
	const float TowardX = Settings.GetEdgeLightDirX() * Step;
	const float TowardY = Settings.GetEdgeLightDirY() * Step;
	if (InField.GetCoverage(InX + TowardX, InY + TowardY, Round) < Threshold)
	{
		return 1.0f + Light;
	}
	return InField.GetCoverage(InX - TowardX, InY - TowardY, Round) < Threshold ? 1.0f - Dark : 1.0f;
}

template <typename TSampler>
float TileMergeBaker::FacePosition(const TSampler& InField, const float InX, const float InY) const
{
	if (!Settings.IsSideView())
	{
		return -1.0f;
	}
	const float Threshold = CoverageThreshold;
	const float Round = Settings.GetRoundness();
	const float Face = Settings.GetSideFacePx() / TextureUnits * static_cast<float>(Subdivision);
	if (InField.GetCoverage(InX, InY + Face, Round) >= Threshold)
	{
		return -1.0f;
	}
	float Near = 0.0f;
	float Far = Face;
	for (int Step = 0; Step < FaceSearchSteps; ++Step)
	{
		const float Middle = (Near + Far) * 0.5f;
		if (InField.GetCoverage(InX, InY + Middle, Round) >= Threshold)
		{
			Near = Middle;
		}
		else
		{
			Far = Middle;
		}
	}
	return Clamp01(1.0f - (Near + Far) * 0.5f / Face);
}

// A lit lip, an evenly shaded side and a dark line where it meets the ground.
float TileMergeBaker::FaceShade(const float InPosition)
{
	if (InPosition < LipEnd)
	{
		return LipShade;
	}
	if (InPosition < FaceFootStart)
	{
		return FaceTopShade + (FaceBottomShade - FaceTopShade) * (InPosition - LipEnd) / (FaceFootStart - LipEnd);
	}
	return FaceFootShade;
}

template <typename TSampler>
void TileMergeBaker::BakeShadowWith(const TSampler& InField, const MergeChunk& InChunk, std::uint8_t* const OutRgba) const
{
	const float Threshold = CoverageThreshold;
	const float Soft = Settings.GetShadowSoft();
	const float Round = Settings.GetRoundness();
	const float CellPixels = static_cast<float>(InChunk.CellPixels);
	const float ToField = static_cast<float>(Subdivision) / TextureUnits;
	const float ReachX = Settings.GetShadowOffsetPx() * ToField;
	const float ReachY = Settings.GetShadowLengthPx() * ToField;
	const float Peak = 255.0f * Settings.GetShadowOpacity();
	const int Width = InChunk.GetWidth();
	const int Height = InChunk.GetHeight();
	for (int Y = 0; Y < Height; ++Y)
	{
		for (int X = 0; X < Width; ++X)
		{
			std::uint8_t* const Pixel = OutRgba + (static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4;
			const float MapX = static_cast<float>(InChunk.FirstColumn) + (static_cast<float>(X - InChunk.PadPixels) + 0.5f) / CellPixels;
			const float MapY = static_cast<float>(InChunk.FirstRow) + (static_cast<float>(Y - InChunk.PadPixels) + 0.5f) / CellPixels;
			const float Own = std::max(InField.GetCoverage(MapX, MapY, Round), InField.GetCoverage(MapX, MapY + Settings.GetRisePx() * ToField, Round));
			const float Footprint = Clamp01((Own - (Threshold - Soft)) / (2.0f * Soft));
			float Strongest = 0.0f;
			for (int Tap = 0; Tap <= ShadowTaps && Strongest < 1.0f; ++Tap)
			{
				const float Along = static_cast<float>(Tap) / static_cast<float>(ShadowTaps);
				const float Coverage = InField.GetCoverage(MapX - ReachX * Along, MapY - ReachY * Along, Round);
				Strongest = std::max(Strongest, Clamp01((Coverage - (Threshold - Soft)) / (2.0f * Soft)));
			}
			Pixel[0] = Pixel[1] = Pixel[2] = 0;
			Pixel[3] = static_cast<std::uint8_t>(Peak * Strongest * (1.0f - Footprint));
		}
	}
}

void TileMergeBaker::MaskOverhang(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* const InOutRgba) const
{
	const float CellPixels = static_cast<float>(InChunk.CellPixels);
	const int Width = InChunk.GetWidth();
	const int Height = InChunk.GetHeight();
	for (int Y = 0; Y < Height; ++Y)
	{
		for (int X = 0; X < Width; ++X)
		{
			std::uint8_t* const Pixel = InOutRgba + (static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4;
			const float MapX = static_cast<float>(InChunk.FirstColumn) + (static_cast<float>(X - InChunk.PadPixels) + 0.5f) / CellPixels;
			const float MapY = static_cast<float>(InChunk.FirstRow) + (static_cast<float>(Y - InChunk.PadPixels) + 0.5f) / CellPixels;
			if (Pixel[3] != 0 && InField.GetCoverage(MapX, MapY, Settings.GetRoundness()) >= CoverageThreshold)
			{
				Pixel[3] = 0;
			}
		}
	}
}

void TileMergeBaker::BakeCached(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* const OutRgba) const
{
	const MergeFieldCache Cache(InField, InChunk.FirstColumn, InChunk.FirstRow, InChunk.FirstColumn + InChunk.Columns, InChunk.FirstRow + InChunk.Rows, ComputeReachCells());
	BakeWith(Cache, InChunk, OutRgba);
}

void TileMergeBaker::BakeShadowCached(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* const OutRgba) const
{
	const MergeFieldCache Cache(InField, InChunk.FirstColumn, InChunk.FirstRow, InChunk.FirstColumn + InChunk.Columns, InChunk.FirstRow + InChunk.Rows, ComputeReachCells());
	BakeShadowWith(Cache, InChunk, OutRgba);
}
} // namespace game::model
