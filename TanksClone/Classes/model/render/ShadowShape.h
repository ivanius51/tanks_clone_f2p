#pragma once

#include "model/base/MathTypes.h"

namespace game::model
{
/**
 * How a shadow is drawn from where it falls: it is the object's silhouette stretched along the fall, like a wall's shadow, so a low
 * sun gives a long shadow that stays joined to the object instead of a copy floating away.
 */
struct ShadowShape
{
	/** Where the stretched shadow's centre sits from the object's centre (half the fall: its near end stays under the object). */
	Vec2f Offset;
	/** Unit direction of the fall (the stretch axis). */
	Vec2f Axis{ Vec2f(1.0f, 0.0f) };
	/** How many times longer the silhouette becomes along the axis. */
	float Stretch{ 1.0f };

	/** InFall is the shadow's reach in the object's own space, InSize the silhouette's size there. */
	static ShadowShape Compute(const Vec2f& InFall, const Vec2f& InSize);
};
} // namespace game::model
