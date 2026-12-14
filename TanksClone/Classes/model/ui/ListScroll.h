#pragma once

// Adapted from Dear ImGui (MIT, third_party/imgui/LICENSE.txt): ImGuiListClipper and ImGui scroll clamping.

namespace game::model
{
/** The rows of a long list that are on screen: [First, Last). */
struct ListWindow
{
	int First{ 0 };
	int Last{ 0 };
};

/** The first row kept inside the list, for InCount rows of which InVisible fit. */
int ClampScroll(int InFirst, int InCount, int InVisible);
ListWindow ClipList(int InFirst, int InCount, int InVisible);
} // namespace game::model
