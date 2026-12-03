#pragma once

#include "model/base/MathTypes.h"

namespace game::model
{
/**
 * The view onto a map: how much it is scaled and where its origin sits inside the view. The scale never leaves the map smaller than the
 * view (0 = the smallest that covers it), so no empty margins show; the map follows the focus (the player) and stops at the map's edges.
 * A fitted view (test galleries) instead shows the whole map, centred, with margins where the shapes differ.
 */
class MapCamera
{
public:
	/** What the screen shows of the map: the map itself when it is smaller than the screen's play area, else the play area (so the camera scrolls); a wide window widens it. */
	static Vec2f ComputeViewSize(const Vec2f& InMapSize, const Vec2f& InPlaySize, float InVisibleWidth);

	static float ComputeScale(int InScalePercent, const Vec2f& InMapSize, const Vec2f& InViewSize);

	static float ComputeFitScale(const Vec2f& InMapSize, const Vec2f& InViewSize);

	/** The part of the map the view shows: the map points whose scaled position falls inside the view. */
	static RectF ComputeWorldView(const Vec2f& InOffset, float InScale, const Vec2f& InViewSize);
	static Vec2f ComputeOffset(const Vec2f& InFocus, float InScale, const Vec2f& InMapSize, const Vec2f& InViewSize);

private:
	static float ComputeAxisOffset(float InFocus, float InScale, float InMapSize, float InViewSize);
};
} // namespace game::model
