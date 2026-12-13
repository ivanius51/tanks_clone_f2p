#include "model/tilemerge/TileMergeBaker.h"

#include <algorithm>
#include <cmath>
#include <type_traits>

#include "model/tilemerge/MergeFieldCache.h"

namespace game::model
{
namespace
{
	constexpr float TextureUnits{ 64.0f };
	constexpr float EdgeBand{ 0.35f };
	constexpr float SoftEdge{ 0.03f };
	constexpr float JitterRange{ 0.9f };
	constexpr int FaceSearchSteps{ 5 };
	constexpr float LipEnd{ 0.06f };
	constexpr float LipShade{ 1.2f };
	constexpr float FaceTopShade{ 0.7f };
	constexpr float FaceBottomShade{ 0.48f };
	constexpr float FaceFootStart{ 0.9f };
	constexpr float FaceFootShade{ 0.26f };
	constexpr float WallTopShade{ 1.1f };
	constexpr int ShadowTaps{ 20 };
	constexpr float EdgeLightPixels{ 2.0f };
	constexpr float JitterFrequency{ 3.1f };
	constexpr float RimShade{ 0.18f };
	constexpr float RimDepth{ 0.1f };
	constexpr float LogWidth{ 16.0f };
	constexpr float CourseHeight{ 16.0f };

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
	, Painter(InSettings, InSeed)
{
}

void TileMergeBaker::SetSeed(const std::uint32_t InSeed)
{
	Seed = InSeed;
	Painter.SetSeed(InSeed);
	CoverageThreshold = Settings.ResolveThreshold(InSeed);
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
	const float ReachPixels{ std::max({ Settings.GetSideFacePx(), Settings.GetRisePx(), EdgeLightPixels, std::fabs(Settings.GetShadowOffsetPx()), std::fabs(Settings.GetShadowLengthPx()) }) };
	return static_cast<int>(std::ceil(ReachPixels / TextureUnits * static_cast<float>(Subdivision))) + 3;
}

template <typename TSampler>
void TileMergeBaker::BakeWith(const TSampler& InField, const MergeChunk& InChunk, std::uint8_t* const OutRgba) const
{
	const float Threshold{ CoverageThreshold };
	const float CellPixels{ static_cast<float>(InChunk.CellPixels) };
	const int Width{ InChunk.GetWidth() };
	const int Height{ InChunk.GetHeight() };
	const float Rise{ Settings.GetRisePx() / TextureUnits * static_cast<float>(Subdivision) };
	for (int Y = 0; Y < Height; ++Y)
	{
		for (int X = 0; X < Width; ++X)
		{
			std::uint8_t* const Pixel = OutRgba + (static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4;
			const float MapX{ static_cast<float>(InChunk.FirstColumn) + (static_cast<float>(X - InChunk.PadPixels) + 0.5f) / CellPixels };
			const float MapY{ static_cast<float>(InChunk.FirstRow) + (static_cast<float>(Y - InChunk.PadPixels) + 0.5f) / CellPixels };
			if constexpr (std::is_same_v<TSampler, MergeFieldCache>)
			{
				if (InField.IsClearlyEmpty(MapX, MapY, Settings) && (Rise <= 0.0f || InField.IsClearlyEmpty(MapX, MapY + Rise, Settings)))
				{
					Pixel[0] = Pixel[1] = Pixel[2] = Pixel[3] = 0;
					continue;
				}
			}
			const float JitterX{ (Painter.Noise(MapX * JitterFrequency, MapY * JitterFrequency) - 0.5f) * JitterRange };
			const float JitterY{ (Painter.Noise(MapX * JitterFrequency + 17.0f, MapY * JitterFrequency + 5.0f) - 0.5f) * JitterRange };
			// a wall pixel above its tile is painted from the tile it stands on
			const bool bRisen{ Rise > 0.0f && InField.GetCoverage(MapX, MapY + Rise, Settings.GetRoundness()) > InField.GetCoverage(MapX, MapY, Settings.GetRoundness()) + 0.001f };
			const float FootY{ bRisen ? MapY + Rise : MapY };
			const MergeSample Sample{ InField.Sample(MapX, FootY, JitterX, JitterY, Settings) };
			if (!Sample.bInside)
			{
				Pixel[0] = Pixel[1] = Pixel[2] = Pixel[3] = 0;
				continue;
			}
			const float Depth{ Sample.Coverage - Threshold };
			const float Edge{ Clamp01(1.0f - Depth / EdgeBand) };
			const float TileX{ MapX / static_cast<float>(Subdivision) };
			const float TileY{ MapY / static_cast<float>(Subdivision) };
			// the top of a wall is seen at a slant: its pattern is shortened up the screen
			const float TopY{ IsFloorMaterial(Sample.Material) ? TileY : (TileY + Settings.GetSideFacePx() / TextureUnits) / Settings.GetTopSquash() };
			MergeColor Color{ Painter.Fill(Sample.Material, TileX, TopY, Edge) };
			if (!IsFloorMaterial(Sample.Material))
			{
				const float Position{ FacePosition(InField, MapX, MapY) };
				const bool bLogs{ Sample.Material == EMergeMaterial::Wood };
				if (Position >= LipEnd || (bLogs && Position >= 0.0f))
				{
					// the side continues the top over the edge on the same columns
					FacePoint Point;
					Point.bOnFace = true;
					const float OnScreen{ Position * Settings.GetSideFacePx() };
					Point.Below = OnScreen / Settings.GetFrontSquash();
					Point.Lip = TopY * TextureUnits - OnScreen / Settings.GetTopSquash();
					const float Course{ Sample.Material == EMergeMaterial::Stone
											? (std::floor((Point.Lip + CourseHeight * 0.5f) / CourseHeight) - 1.0f) * CourseHeight + Point.Below
											: TopY * TextureUnits };
					Color = Painter.Fill(Sample.Material, TileX, Course / TextureUnits, Edge, Point);
				}
				else if (bLogs && Settings.IsSideView()
						 && InField.GetCoverage(MapX, MapY + (Settings.GetSideFacePx() + LogWidth * 0.5f * Settings.GetTopSquash()) / TextureUnits * static_cast<float>(Subdivision), Settings.GetRoundness()) < CoverageThreshold)
				{
					FacePoint Point;
					Point.bNearLip = true;
					Color = Painter.Fill(Sample.Material, TileX, TopY, Edge, Point);
				}
				const float Lit{ Position >= 0.0f ? FaceShade(bLogs ? std::max(Position, LipEnd) : Position) : (Settings.IsSideView() ? WallTopShade : 1.0f) };
				const float Face{ Lit * EdgeLightShade(InField, MapX, FootY) };
				Color = { Color.R * Face, Color.G * Face, Color.B * Face };
			}
			const float Rim{ 1.0f - RimShade + RimShade * Clamp01(Depth / RimDepth) };
			Color = { Color.R * Rim, Color.G * Rim, Color.B * Rim };
			if (IsFloorMaterial(Sample.Material))
			{
				const FloorSeasonTint& Season{ Settings.GetSeasonTint(Sample.Material) };
				if (!Season.IsIdentity())
				{
					const float Patch{ Season.Amount * (0.4f + 1.2f * Painter.Noise(TileX * 3.0f + 17.0f, TileY * 3.0f + 5.0f)) };
					Color = { Color.R * Season.Mul[0] / 255.0f, Color.G * Season.Mul[1] / 255.0f, Color.B * Season.Mul[2] / 255.0f };
					Color = { Color.R + (Season.Mix[0] - Color.R) * Patch, Color.G + (Season.Mix[1] - Color.G) * Patch, Color.B + (Season.Mix[2] - Color.B) * Patch };
				}
			}
			Painter.AddOverlay(Color, TileX, TileY, FloorToInt(TileX * TextureUnits), FloorToInt(TileY * TextureUnits), Edge);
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
	const float Light{ Settings.GetEdgeLight() };
	const float Dark{ Settings.GetEdgeDark() };
	if (Light <= 0.0f && Dark <= 0.0f)
	{
		return 1.0f;
	}
	const float Threshold{ CoverageThreshold };
	const float Round{ Settings.GetRoundness() };
	const float Step{ Settings.GetEdgeLightPx() / TextureUnits * static_cast<float>(Subdivision) };
	const float TowardX{ Settings.GetEdgeLightDirX() * Step };
	const float TowardY{ Settings.GetEdgeLightDirY() * Step };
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
	const float Threshold{ CoverageThreshold };
	const float Round{ Settings.GetRoundness() };
	const float Face{ Settings.GetSideFacePx() / TextureUnits * static_cast<float>(Subdivision) };
	if (InField.GetCoverage(InX, InY + Face, Round) >= Threshold)
	{
		return -1.0f;
	}
	float Near{ 0.0f };
	float Far{ Face };
	for (int Step = 0; Step < FaceSearchSteps; ++Step)
	{
		const float Middle{ (Near + Far) * 0.5f };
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
	const float Threshold{ CoverageThreshold };
	const float Soft{ Settings.GetShadowSoft() };
	const float Round{ Settings.GetRoundness() };
	const float CellPixels{ static_cast<float>(InChunk.CellPixels) };
	const float ToField{ static_cast<float>(Subdivision) / TextureUnits };
	const float ReachX{ Settings.GetShadowOffsetPx() * ToField };
	const float ReachY{ Settings.GetShadowLengthPx() * ToField };
	const float Peak{ 255.0f * Settings.GetShadowOpacity() };
	const int Width{ InChunk.GetWidth() };
	const int Height{ InChunk.GetHeight() };
	for (int Y = 0; Y < Height; ++Y)
	{
		for (int X = 0; X < Width; ++X)
		{
			std::uint8_t* const Pixel = OutRgba + (static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4;
			const float MapX{ static_cast<float>(InChunk.FirstColumn) + (static_cast<float>(X - InChunk.PadPixels) + 0.5f) / CellPixels };
			const float MapY{ static_cast<float>(InChunk.FirstRow) + (static_cast<float>(Y - InChunk.PadPixels) + 0.5f) / CellPixels };
			const float Own{ std::max(InField.GetCoverage(MapX, MapY, Round), InField.GetCoverage(MapX, MapY + Settings.GetRisePx() * ToField, Round)) };
			const float Footprint{ Clamp01((Own - (Threshold - Soft)) / (2.0f * Soft)) };
			float Strongest{ 0.0f };
			for (int Tap = 0; Tap <= ShadowTaps && Strongest < 1.0f; ++Tap)
			{
				const float Along{ static_cast<float>(Tap) / static_cast<float>(ShadowTaps) };
				const float Coverage{ InField.GetCoverage(MapX - ReachX * Along, MapY - ReachY * Along, Round) };
				Strongest = std::max(Strongest, Clamp01((Coverage - (Threshold - Soft)) / (2.0f * Soft)));
			}
			Pixel[0] = Pixel[1] = Pixel[2] = 0;
			Pixel[3] = static_cast<std::uint8_t>(Peak * Strongest * (1.0f - Footprint));
		}
	}
}

void TileMergeBaker::MaskOverhang(const TileMergeField& InField, const MergeChunk& InChunk, std::uint8_t* const InOutRgba) const
{
	const float CellPixels{ static_cast<float>(InChunk.CellPixels) };
	const int Width{ InChunk.GetWidth() };
	const int Height{ InChunk.GetHeight() };
	for (int Y = 0; Y < Height; ++Y)
	{
		for (int X = 0; X < Width; ++X)
		{
			std::uint8_t* const Pixel = InOutRgba + (static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4;
			const float MapX{ static_cast<float>(InChunk.FirstColumn) + (static_cast<float>(X - InChunk.PadPixels) + 0.5f) / CellPixels };
			const float MapY{ static_cast<float>(InChunk.FirstRow) + (static_cast<float>(Y - InChunk.PadPixels) + 0.5f) / CellPixels };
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
