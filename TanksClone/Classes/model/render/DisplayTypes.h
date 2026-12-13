#pragma once

#include "Structs/PixelPoint.h"

namespace game
{
enum class EWindowMode
{
	Windowed = 0,
	Borderless = 1,
	BorderlessWindow = 2,
	Count
};

struct PixelSize
{
	int Width;
	int Height;
};

struct PixelRect
{
	int Left;
	int Top;
	int Right;
	int Bottom;
};

/** The texture set in use; HD has twice the pixels per tile of SD (32 and 64 for the same sprite). */
enum class ETextureQuality
{
	Sd,
	Hd,
};
constexpr int TextureQualityCount{ 2 };
} // namespace game
