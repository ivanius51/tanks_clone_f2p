#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "model/base/MathTypes.h"
#include "templates/TContainers.h"

namespace game::model
{
/** The ground one edge of a block hides from a point light: the edge and its two ends pushed away from the light. */
struct ShadowQuad
{
	std::array<Vec2f, 4> Points;
};

/**
 * Adds the shadows a block casts from a light: one quad behind every edge that faces away, so the block's lit side stays
 * lit. A block out of the light's reach or around the light itself casts none.
 */
inline void AppendShadowQuads(const Vec2f& InLight, const float InRadius, const RectF& InBlock, TArray<ShadowQuad>& OutQuads)
{
	const float Left{ InBlock.Origin.X };
	const float Bottom{ InBlock.Origin.Y };
	const float Right{ Left + InBlock.Size.X };
	const float Top{ Bottom + InBlock.Size.Y };
	const bool bAround{ InLight.X >= Left && InLight.X <= Right && InLight.Y >= Bottom && InLight.Y <= Top };
	const float NearX{ std::clamp(InLight.X, Left, Right) - InLight.X };
	const float NearY{ std::clamp(InLight.Y, Bottom, Top) - InLight.Y };
	if (bAround || NearX * NearX + NearY * NearY >= InRadius * InRadius)
	{
		return;
	}
	// Far enough that the end of the shadow is outside the light.
	const float Reach{ InRadius * 4.0f };
	const auto Push = [&InLight, Reach](const Vec2f& InPoint)
	{
		const float X = InPoint.X - InLight.X;
		const float Y{ InPoint.Y - InLight.Y };
		const float Length{ std::max(0.001f, std::sqrt(X * X + Y * Y)) };
		return Vec2f(InPoint.X + X / Length * Reach, InPoint.Y + Y / Length * Reach);
	};
	const auto Add = [&OutQuads, &Push](const Vec2f& InFrom, const Vec2f& InTo)
	{
		OutQuads.PushBack({ { InFrom, InTo, Push(InTo), Push(InFrom) } });
	};
	if (InLight.X < Left)
	{
		Add({ Right, Bottom }, { Right, Top });
	}
	if (InLight.X > Right)
	{
		Add({ Left, Bottom }, { Left, Top });
	}
	if (InLight.Y < Bottom)
	{
		Add({ Left, Top }, { Right, Top });
	}
	if (InLight.Y > Top)
	{
		Add({ Left, Bottom }, { Right, Bottom });
	}
}
} // namespace game::model
