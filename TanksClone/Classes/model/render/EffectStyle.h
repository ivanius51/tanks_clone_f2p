#pragma once

#include "model/base/MathTypes.h"
#include "templates/TStoredString.h"

namespace game::model
{
/** Per-use changes to an effect: size across and along the shot, playback speed, tint. */
struct EffectStyle
{
	float Width{ 1.0f };
	float Length{ 1.0f };
	float Speed{ 1.0f };
	Color Tint{ Color(255, 255, 255) };
	/** The effect to play instead of the tank's default muzzle effect; empty keeps the default. */
	FPersistentString Effect;
	float LightRadius{ 1.0f };
	float LightIntensity{ 1.0f };
	bool bLightColor{ false };
	Color LightColor{ Color(255, 255, 255) };
	/** Draws the bright flare sprite at the muzzle; off for effects that are not a shot (a mine placed). */
	bool bFlare{ true };
	/** Effect played after the muzzle one, e.g. smoke left behind; empty plays none. */
	FPersistentString Smoke;
	/** Seconds before the effect starts; the smoke waits for the muzzle animation. */
	float Delay{ 0.0f };
};
} // namespace game::model
