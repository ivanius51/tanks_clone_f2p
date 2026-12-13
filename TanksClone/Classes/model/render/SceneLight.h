#pragma once

#include "model/base/ConfigNode.h"
#include "model/base/MathTypes.h"

namespace game::model
{
/**
 * The one light of a scene: where it comes from (azimuth, counterclockwise from +X, the direction toward the light)
 * and how high it stands (elevation). Gives the ground shadow offset of anything by its height and the shade of an edge
 * by the way it faces; also carries the shadow look, the ambient color and the highlight.
 */
class SceneLight
{
public:
	void Load(const IConfigNode& InNode);

	float GetAzimuthDeg() const { return AzimuthDeg; }
	void SetAzimuthDeg(float InDegrees);
	float GetElevationDeg() const { return ElevationDeg; }
	void SetElevationDeg(float InDegrees);

	Vec2f GetDirection() const;
	Vec2f GetShadowOffset(float InHeight) const;
	float GetEdgeShade(const Vec2f& InNormal, float InStrength) const;

	Color GetShadowColor() const { return ShadowColor; }
	float GetShadowOpacity() const { return ShadowOpacity; }
	float GetShadowSoft() const { return ShadowSoft; }
	/** A sprite shadow falls this share of the light's full length: a low sun would cut it loose from its caster. */
	float GetSpriteShadowLength() const { return SpriteShadowLength; }
	/** Shadows come from one height pass over the screen instead of each object's own. */
	bool IsHeightPass() const { return bHeightPass; }
	void SetHeightPass(bool bInOn) { bHeightPass = bInOn; }
	void SetShadowOpacity(float InOpacity);
	void SetAmbient(const Color& InColor) { Ambient = InColor; }
	Color GetAmbient() const { return Ambient; }
	Color GetHighlight() const { return Highlight; }
	float GetHighlightStrength() const { return HighlightStrength; }
	void SetHighlightStrength(float InStrength);
	float GetRimPx() const { return RimPx; }
	void SetRimPx(float InPixels);
	float GetEdgeDark() const { return EdgeDark; }
	void SetEdgeDark(float InStrength);
	/** How much the sprite light treats texture brightness as height (a bump without a height map). */
	float GetBumpStrength() const { return BumpStrength; }
	void SetBumpStrength(float InStrength);
	/** The light direction in the texture of a sprite turned clockwise by InRotationDeg (texture V grows downward). */
	Vec2f GetTextureDirection(float InRotationDeg) const;

	static constexpr float MinElevationDeg = 10.0f;
	static constexpr float MaxElevationDeg = 90.0f;

private:
	float AzimuthDeg{ 111.3f };
	float ElevationDeg{ 53.0f };
	Color ShadowColor{ 0, 0, 0 };
	float ShadowOpacity{ 0.5f };
	float ShadowSoft{ 0.25f };
	float SpriteShadowLength{ 0.5f };
	bool bHeightPass{ false };
	Color Ambient{ 255, 255, 255 };
	Color Highlight{ 255, 250, 235 };
	float HighlightStrength{ 0.3f };
	float RimPx{ 1.5f };
	float EdgeDark{ 0.3f };
	float BumpStrength{ 1.5f };
};
} // namespace game::model
