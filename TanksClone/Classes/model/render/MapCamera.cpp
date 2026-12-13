#include "model/render/MapCamera.h"

#include <algorithm>

namespace game::model
{

Vec2f MapCamera::ComputeViewSize(const Vec2f& InMapSize, const Vec2f& InPlaySize, const float InVisibleWidth)
{
	return { std::max(InVisibleWidth, std::min(InMapSize.X, InPlaySize.X)), std::min(InMapSize.Y, InPlaySize.Y) };
}

float MapCamera::ComputeScale(const int InScalePercent, const Vec2f& InMapSize, const Vec2f& InViewSize)
{
	const float Wanted{ InScalePercent > 0 ? static_cast<float>(InScalePercent) / 100.0f : 0.0f };
	if (InMapSize.X <= 0.0f || InMapSize.Y <= 0.0f)
	{
		return Wanted > 0.0f ? Wanted : 1.0f;
	}
	// The whole map always fits the view (borders on the spare axis): a scale too big for either axis is not the floor.
	return std::max(Wanted, std::min(InViewSize.X / InMapSize.X, InViewSize.Y / InMapSize.Y));
}

float MapCamera::ComputeFitScale(const Vec2f& InMapSize, const Vec2f& InViewSize)
{
	if (InMapSize.X <= 0.0f || InMapSize.Y <= 0.0f)
	{
		return 1.0f;
	}
	return std::min(InViewSize.X / InMapSize.X, InViewSize.Y / InMapSize.Y);
}

RectF MapCamera::ComputeWorldView(const Vec2f& InOffset, const float InScale, const Vec2f& InViewSize)
{
	const float Scale{ InScale > 0.0f ? InScale : 1.0f };
	return RectF(-InOffset.X / Scale, -InOffset.Y / Scale, InViewSize.X / Scale, InViewSize.Y / Scale);
}

Vec2f MapCamera::ComputeOffset(const Vec2f& InFocus, const float InScale, const Vec2f& InMapSize, const Vec2f& InViewSize)
{
	return { ComputeAxisOffset(InFocus.X, InScale, InMapSize.X, InViewSize.X), ComputeAxisOffset(InFocus.Y, InScale, InMapSize.Y, InViewSize.Y) };
}

MapCamera::GroupView MapCamera::ComputeGroupView(const TArray<Vec2f>& InPoints, const float InScale, const float InMinScale, const float InMargin, const Vec2f& InViewSize)
{
	if (InPoints.Size() == 0)
	{
		return { Vec2f(), InScale };
	}
	Vec2f Low{ InPoints[0] };
	Vec2f High{ InPoints[0] };
	for (std::size_t Index = 1; Index < InPoints.Size(); ++Index)
	{
		Low = { std::min(Low.X, InPoints[Index].X), std::min(Low.Y, InPoints[Index].Y) };
		High = { std::max(High.X, InPoints[Index].X), std::max(High.Y, InPoints[Index].Y) };
	}
	GroupView Result;
	Result.Focus = { (Low.X + High.X) * 0.5f, (Low.Y + High.Y) * 0.5f };
	Result.Scale = InScale;
	const float Wide{ std::max(High.X - Low.X, 1.0f) };
	const float Tall{ std::max(High.Y - Low.Y, 1.0f) };
	// The margin is on the screen, so it keeps its size as the camera zooms out. A view not bigger than its margins gets the floor.
	const float Floor{ std::min(InMinScale, InScale) };
	const float Fits{ std::min((InViewSize.X - InMargin * 2.0f) / Wide, (InViewSize.Y - InMargin * 2.0f) / Tall) };
	if (Fits < InScale)
	{
		Result.Scale = std::max(Fits, Floor);
	}
	return Result;
}

float MapCamera::ComputeAxisOffset(const float InFocus, const float InScale, const float InMapSize, const float InViewSize)
{
	const float Scaled{ InMapSize * InScale };
	if (Scaled <= InViewSize)
	{
		return (InViewSize - Scaled) * 0.5f;
	}
	return std::clamp(InViewSize * 0.5f - InFocus * InScale, InViewSize - Scaled, 0.0f);
}

} // namespace game::model
