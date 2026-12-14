#pragma once

#include "model/base/MathTypes.h"
#include "templates/TContainers.h"

// Adapted from Dear ImGui (MIT, third_party/imgui/LICENSE.txt): ImGui::NavScoreItem.

namespace game::model
{
enum class NavDirection
{
	Up,
	Down,
	Left,
	Right
};

/**
 * The item a direction key should move to from InCurrent, judged by where the items are (Y up); -1 when nothing lies
 * that way. Up and down stay within InCurrent's column (items that overlap it sideways); left and right take only
 * items clear of it sideways, also one that is diagonally that way.
 */
int FindNeighbour(const RectF& InCurrent, const TArray<RectF>& InItems, NavDirection InDirection);
} // namespace game::model
