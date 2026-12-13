#include "model/render/DecorMood.h"

#include <algorithm>
#include <cmath>

namespace game::model
{
namespace
{
	float Lattice(const int InX, const int InY, const unsigned InSeed)
	{
		std::uint32_t Value{ static_cast<std::uint32_t>(InX) * 374761393u + static_cast<std::uint32_t>(InY) * 668265263u + InSeed * 2246822519u };
		Value = (Value ^ (Value >> 13)) * 1274126177u;
		Value ^= Value >> 16;
		return static_cast<float>(Value & 0xFFFFu) / 65535.0f * 2.0f - 1.0f;
	}

	float ValueNoise(const float InX, const float InY, const unsigned InSeed)
	{
		const int X0{ static_cast<int>(std::floor(InX)) };
		const int Y0{ static_cast<int>(std::floor(InY)) };
		const float FX{ InX - static_cast<float>(X0) };
		const float FY{ InY - static_cast<float>(Y0) };
		const float SX{ FX * FX * (3.0f - 2.0f * FX) };
		const float SY{ FY * FY * (3.0f - 2.0f * FY) };
		const float Top{ Lattice(X0, Y0, InSeed) + (Lattice(X0 + 1, Y0, InSeed) - Lattice(X0, Y0, InSeed)) * SX };
		const float Bottom{ Lattice(X0, Y0 + 1, InSeed) + (Lattice(X0 + 1, Y0 + 1, InSeed) - Lattice(X0, Y0 + 1, InSeed)) * SX };
		return Top + (Bottom - Top) * SY;
	}
}

TArray<std::uint8_t> DecorMood::Generate(const int InWidth, const int InHeight, const unsigned InSeed, const float InAmount, const float InScaleSamples, const std::uint8_t* InTint)
{
	TArray<std::uint8_t> Pixels;
	if (InWidth <= 0 || InHeight <= 0)
	{
		return Pixels;
	}
	Pixels.Resize(static_cast<std::size_t>(InWidth) * static_cast<std::size_t>(InHeight) * 4, 255);
	const float Scale{ std::max(1.0f, InScaleSamples) };
	for (int Y = 0; Y < InHeight; ++Y)
	{
		for (int X = 0; X < InWidth; ++X)
		{
			const float Big{ ValueNoise(static_cast<float>(X) / Scale, static_cast<float>(Y) / Scale, InSeed) };
			const float Small{ ValueNoise(static_cast<float>(X) / (Scale * 0.35f), static_cast<float>(Y) / (Scale * 0.35f), InSeed + 17u) };
			const float Drift{ std::clamp(Big * 0.7f + Small * 0.3f, -1.0f, 1.0f) * InAmount };
			std::uint8_t* const Pixel = &Pixels[(static_cast<std::size_t>(Y) * static_cast<std::size_t>(InWidth) + static_cast<std::size_t>(X)) * 4];
			for (int Channel = 0; Channel < 3; ++Channel)
			{
				// 128 is neutral; the tint lets lighter drifts lean to the season's colour
				const float Warm{ InTint ? (static_cast<float>(InTint[Channel]) / 255.0f - 1.0f) * 0.5f * std::max(0.0f, Drift) : 0.0f };
				Pixel[Channel] = static_cast<std::uint8_t>(std::clamp(128.0f * (1.0f + Drift + Warm), 0.0f, 255.0f));
			}
		}
	}
	return Pixels;
}
} // namespace game::model
