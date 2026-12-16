#pragma once

namespace game::viewmodel
{
class WidgetEditSession;
}

namespace game::view::cocos
{
/**
 * The widget editor's numbers and choices as a Dear ImGui window: the same viewmodel::WidgetEditSession the cocos panel steps, so
 * the two can be compared side by side. Depends on ImGui and the session alone (no engine), so it can move to another engine
 * unchanged; ImGuiHost is what puts it on screen. Does nothing without TANKS_IMGUI.
 * @return true when the session changed this frame (the picture must be rebuilt).
 */
bool DrawWidgetEditPanel(viewmodel::WidgetEditSession& InSession);
} // namespace game::view::cocos
