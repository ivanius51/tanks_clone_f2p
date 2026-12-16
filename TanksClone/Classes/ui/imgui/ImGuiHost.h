#pragma once

#include "templates/TFunction.h"

namespace cocos2d
{
class Node;
class EventListenerMouse;
} // namespace cocos2d

namespace game::view::cocos
{
/**
 * Runs Dear ImGui (third_party/imgui, MIT) inside the cocos2d-x frame: a node on top of the scene runs a render command that
 * feeds the mouse and the clock in, calls the draw function to build the panels, and draws them with ImGui's OpenGL 3 backend
 * (so a screenshot taken by the engine shows them too). This is the only engine
 * and platform specific part of the ImGui editors; the panels depend on ImGui and the engine-free edit sessions alone. Without
 * TANKS_IMGUI (a build that does not link ImGui) every call does nothing. One owner at a time (the context is global to ImGui).
 */
class ImGuiHost
{
public:
	using DrawFunction = TFunction<void(), UiCallbackInlineSize>;

	ImGuiHost() = default;
	ImGuiHost(const ImGuiHost&) = delete;
	ImGuiHost& operator=(const ImGuiHost&) = delete;
	~ImGuiHost();

	/** Starts drawing every frame over InParent; false when this build has no ImGui or there is no window. */
	bool Start(cocos2d::Node* InParent, DrawFunction InDraw);
	void Stop();
	bool IsRunning() const { return Layer != nullptr; }
	/** The mouse is over an ImGui panel or dragging one: the scene underneath must not react to it. */
	bool WantsMouse() const;

	/** Called by the render command; public so the layer node (in the .cpp) can reach it. */
	void DrawFrame();

private:
	DrawFunction Draw;
	cocos2d::Node* Layer{ nullptr };
	cocos2d::EventListenerMouse* Scroll{ nullptr };
	float ScrollY{ 0.0f };
};
} // namespace game::view::cocos
