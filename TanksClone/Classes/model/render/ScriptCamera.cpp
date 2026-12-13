#include "model/render/ScriptCamera.h"

#include <algorithm>

namespace game::model
{

namespace
{
	Vec2f Lerp(const Vec2f& InFrom, const Vec2f& InTo, const float InShare)
	{
		return Vec2f(InFrom.X + (InTo.X - InFrom.X) * InShare, InFrom.Y + (InTo.Y - InFrom.Y) * InShare);
	}
}

float ScriptCamera::Ease(const float InTime, const float InDuration)
{
	if (InDuration <= 0.0f)
	{
		return 1.0f;
	}
	const float Share{ std::clamp(InTime / InDuration, 0.0f, 1.0f) };
	return Share * Share * (3.0f - 2.0f * Share);
}

void ScriptCamera::SetZoom(const float InZoom, const float InSeconds)
{
	ZoomFrom = Zoom;
	ZoomTo = InZoom;
	ZoomTime = 0.0f;
	ZoomDuration = std::max(InSeconds, 0.0f);
}

void ScriptCamera::FocusOn(const Vec2f& InPoint, const float InSeconds)
{
	Mode = FocusMode::Point;
	FocusFrom = Focus;
	FocusTo = InPoint;
	FocusTime = 0.0f;
	FocusDuration = std::max(InSeconds, 0.0f);
}

void ScriptCamera::SetFocusPoint(const Vec2f& InPoint)
{
	FocusTo = InPoint;
}

void ScriptCamera::Reset(const float InSeconds)
{
	ZoomFrom = Zoom;
	ZoomTo = 1.0f;
	ZoomTime = 0.0f;
	ZoomDuration = std::max(InSeconds, 0.0f);
	if (Mode == FocusMode::Follow)
	{
		return;
	}
	Mode = FocusMode::Returning;
	FocusFrom = Focus;
	FocusTime = 0.0f;
	FocusDuration = std::max(InSeconds, 0.0f);
}

void ScriptCamera::Update(const float InDelta, const Vec2f& InFollowPoint)
{
	ZoomTime += InDelta;
	Zoom = ZoomFrom + (ZoomTo - ZoomFrom) * Ease(ZoomTime, ZoomDuration);
	FocusTime += InDelta;
	switch (Mode)
	{
	case FocusMode::Follow:
		Focus = InFollowPoint;
		break;
	case FocusMode::Point:
		Focus = Lerp(FocusFrom, FocusTo, Ease(FocusTime, FocusDuration));
		break;
	case FocusMode::Returning:
		Focus = Lerp(FocusFrom, InFollowPoint, Ease(FocusTime, FocusDuration));
		if (FocusTime >= FocusDuration)
		{
			Mode = FocusMode::Follow;
			Focus = InFollowPoint;
		}
		break;
	}
}

Vec2f ScriptCamera::GetFocus() const
{
	return Focus;
}

float ScriptCamera::GetZoom() const
{
	return Zoom;
}

bool ScriptCamera::IsActive() const
{
	return Mode != FocusMode::Follow || Zoom != 1.0f || ZoomTo != 1.0f;
}

} // namespace game::model
