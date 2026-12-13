#pragma once

#include "model/base/MathTypes.h"

namespace game::model
{
/**
 * The camera moves a level script asks for: a zoom on top of the normal map scale and a focus that leaves the player,
 * eases to a point (which may keep moving, like a tank) and later eases back. Times are seconds; 0 is instant.
 */
class ScriptCamera
{
public:
	void SetZoom(float InZoom, float InSeconds);
	void FocusOn(const Vec2f& InPoint, float InSeconds);
	void SetFocusPoint(const Vec2f& InPoint);
	void Reset(float InSeconds);
	void Update(float InDelta, const Vec2f& InFollowPoint);

	Vec2f GetFocus() const;
	float GetZoom() const;
	bool IsActive() const;

private:
	enum class FocusMode
	{
		Follow,
		Point,
		Returning
	};

	static float Ease(float InTime, float InDuration);

	FocusMode Mode{ FocusMode::Follow };
	Vec2f Focus;
	Vec2f FocusFrom;
	Vec2f FocusTo;
	float FocusTime{ 0.0f };
	float FocusDuration{ 0.0f };
	float Zoom{ 1.0f };
	float ZoomFrom{ 1.0f };
	float ZoomTo{ 1.0f };
	float ZoomTime{ 0.0f };
	float ZoomDuration{ 0.0f };
};
} // namespace game::model
