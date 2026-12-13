#include "model/render/SceneLight.h"

#include <algorithm>
#include <cmath>

namespace game::model
{
namespace
{
	constexpr float DegreesToRadians{ 3.14159265358979f / 180.0f };
	constexpr float MaxRimPx{ 8.0f };
	constexpr float MaxBumpStrength{ 8.0f };

	Color ReadColor(const IConfigNode& InNode, const std::string_view InKey, const Color InDefault)
	{
		TArray<int> Channels;
		InNode.TryRead(InKey, Channels);
		if (Channels.Size() < 3)
		{
			return InDefault;
		}
		const auto Channel = [&Channels](const size_t InIndex)
		{
			return static_cast<std::uint8_t>(std::clamp(Channels[InIndex], 0, 255));
		};
		return { Channel(0), Channel(1), Channel(2) };
	}
}

void SceneLight::Load(const IConfigNode& InNode)
{
	SetAzimuthDeg(InNode.GetValueOr("azimuth_deg", AzimuthDeg));
	SetElevationDeg(InNode.GetValueOr("elevation_deg", ElevationDeg));
	ShadowColor = ReadColor(InNode, "shadow_color", ShadowColor);
	ShadowOpacity = std::clamp(InNode.GetValueOr("shadow_opacity", ShadowOpacity), 0.0f, 1.0f);
	ShadowSoft = std::clamp(InNode.GetValueOr("shadow_soft", ShadowSoft), 0.02f, 0.5f);
	SpriteShadowLength = std::clamp(InNode.GetValueOr("sprite_shadow_length", SpriteShadowLength), 0.0f, 1.0f);
	bHeightPass = InNode.GetValueOr("height_pass", bHeightPass);
	Ambient = ReadColor(InNode, "ambient", Ambient);
	Highlight = ReadColor(InNode, "highlight", Highlight);
	HighlightStrength = std::clamp(InNode.GetValueOr("highlight_strength", HighlightStrength), 0.0f, 1.0f);
	RimPx = std::clamp(InNode.GetValueOr("rim_px", RimPx), 0.0f, MaxRimPx);
	EdgeDark = std::clamp(InNode.GetValueOr("edge_dark", EdgeDark), 0.0f, 1.0f);
	BumpStrength = std::clamp(InNode.GetValueOr("bump_strength", BumpStrength), 0.0f, MaxBumpStrength);
}

void SceneLight::SetShadowOpacity(const float InOpacity)
{
	ShadowOpacity = std::clamp(InOpacity, 0.0f, 1.0f);
}

void SceneLight::SetHighlightStrength(const float InStrength)
{
	HighlightStrength = std::clamp(InStrength, 0.0f, 1.0f);
}

void SceneLight::SetRimPx(const float InPixels)
{
	RimPx = std::clamp(InPixels, 0.0f, MaxRimPx);
}

void SceneLight::SetEdgeDark(const float InStrength)
{
	EdgeDark = std::clamp(InStrength, 0.0f, 1.0f);
}

void SceneLight::SetBumpStrength(const float InStrength)
{
	BumpStrength = std::clamp(InStrength, 0.0f, MaxBumpStrength);
}

Vec2f SceneLight::GetTextureDirection(const float InRotationDeg) const
{
	const float Radians{ (AzimuthDeg + InRotationDeg) * DegreesToRadians };
	return { std::cos(Radians), -std::sin(Radians) };
}

void SceneLight::SetAzimuthDeg(const float InDegrees)
{
	AzimuthDeg = std::fmod(std::fmod(InDegrees, 360.0f) + 360.0f, 360.0f);
}

void SceneLight::SetElevationDeg(const float InDegrees)
{
	ElevationDeg = std::clamp(InDegrees, MinElevationDeg, MaxElevationDeg);
}

Vec2f SceneLight::GetDirection() const
{
	const float Radians{ AzimuthDeg * DegreesToRadians };
	return { std::cos(Radians), std::sin(Radians) };
}

Vec2f SceneLight::GetShadowOffset(const float InHeight) const
{
	const float Length{ InHeight / std::tan(ElevationDeg * DegreesToRadians) };
	return -GetDirection() * Length;
}

float SceneLight::GetEdgeShade(const Vec2f& InNormal, const float InStrength) const
{
	const Vec2f Direction{ GetDirection() };
	const float Facing{ std::clamp(InNormal.X * Direction.X + InNormal.Y * Direction.Y, -1.0f, 1.0f) };
	return 1.0f + Facing * InStrength;
}
} // namespace game::model
