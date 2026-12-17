#include "ui/imgui/ImGuiHost.h"

#ifdef TANKS_IMGUI
#include <algorithm>

#include "cocos2d.h"
#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"

namespace game::view::cocos
{
namespace
{
	/** The node that puts ImGui's drawing into the engine's render queue, after everything else of the scene. */
	class ImGuiLayer : public cocos2d::Node
	{
	public:
		static ImGuiLayer* Create(ImGuiHost* const InHost)
		{
			auto* const Result{ new ImGuiLayer() };
			Result->Host = InHost;
			Result->autorelease();
			return Result;
		}

		void draw(cocos2d::Renderer* const InRenderer, const cocos2d::Mat4&, const uint32_t) override
		{
			Command.init(CommandDepth);
			Command.func = [this]()
			{ Host->DrawFrame(); };
			InRenderer->addCommand(&Command);
		}

	private:
		/** Above the scene and its widgets, below the engine's screenshot command. */
		static constexpr float CommandDepth{ 1.0e9f };

		ImGuiHost* Host{ nullptr };
		cocos2d::CustomCommand Command;
	};

	/** The keys ImGui navigates and edits with, polled from the window each frame. */
	struct KeyPair
	{
		int Glfw;
		ImGuiKey Key;
	};

	constexpr KeyPair GPolledKeys[]{
		{ GLFW_KEY_TAB, ImGuiKey_Tab }, { GLFW_KEY_LEFT, ImGuiKey_LeftArrow }, { GLFW_KEY_RIGHT, ImGuiKey_RightArrow },
		{ GLFW_KEY_UP, ImGuiKey_UpArrow }, { GLFW_KEY_DOWN, ImGuiKey_DownArrow }, { GLFW_KEY_ENTER, ImGuiKey_Enter },
		{ GLFW_KEY_SPACE, ImGuiKey_Space }, { GLFW_KEY_BACKSPACE, ImGuiKey_Backspace }, { GLFW_KEY_DELETE, ImGuiKey_Delete },
		{ GLFW_KEY_HOME, ImGuiKey_Home }, { GLFW_KEY_END, ImGuiKey_End }, { GLFW_KEY_PAGE_UP, ImGuiKey_PageUp },
		{ GLFW_KEY_PAGE_DOWN, ImGuiKey_PageDown }, { GLFW_KEY_LEFT_CONTROL, ImGuiKey_LeftCtrl }, { GLFW_KEY_RIGHT_CONTROL, ImGuiKey_RightCtrl },
		{ GLFW_KEY_LEFT_SHIFT, ImGuiKey_LeftShift }, { GLFW_KEY_RIGHT_SHIFT, ImGuiKey_RightShift }, { GLFW_KEY_Z, ImGuiKey_Z }, { GLFW_KEY_Y, ImGuiKey_Y }
	};

	cocos2d::GLViewImpl* GetWindowView()
	{
		return dynamic_cast<cocos2d::GLViewImpl*>(cocos2d::Director::getInstance()->getOpenGLView());
	}
} // namespace

ImGuiHost::~ImGuiHost()
{
	Stop();
}

bool ImGuiHost::Start(cocos2d::Node* const InParent, DrawFunction InDraw)
{
	const cocos2d::GLViewImpl* const View{ GetWindowView() };
	if (Layer || !InParent || !View || !View->getWindow())
	{
		return false;
	}
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& Io{ ImGui::GetIO() };
	Io.IniFilename = nullptr;
	Io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	ImGui::StyleColorsDark();
	if (!ImGui_ImplOpenGL3_Init("#version 130"))
	{
		ImGui::DestroyContext();
		return false;
	}
	Draw = std::move(InDraw);
	cocos2d::EventDispatcher* const Dispatcher{ cocos2d::Director::getInstance()->getEventDispatcher() };
	Layer = ImGuiLayer::Create(this);
	InParent->addChild(Layer, 1000);
	Scroll = cocos2d::EventListenerMouse::create();
	Scroll->onMouseScroll = [this](cocos2d::Event* const InEvent)
	{ ScrollY += static_cast<cocos2d::EventMouse*>(InEvent)->getScrollY() * -1.0f; };
	Dispatcher->addEventListenerWithFixedPriority(Scroll, 1);
	return true;
}

void ImGuiHost::Stop()
{
	if (!Layer)
	{
		return;
	}
	cocos2d::EventDispatcher* const Dispatcher{ cocos2d::Director::getInstance()->getEventDispatcher() };
	Dispatcher->removeEventListener(Scroll);
	if (Layer->getParent())
	{
		Layer->removeFromParent();
	}
	Layer = nullptr;
	Scroll = nullptr;
	ImGui_ImplOpenGL3_Shutdown();
	ImGui::DestroyContext();
	Draw = DrawFunction();
}

bool ImGuiHost::WantsMouse() const
{
	return Layer && ImGui::GetIO().WantCaptureMouse;
}
}

void ImGuiHost::DrawFrame()
{
	const cocos2d::GLViewImpl* const View{ GetWindowView() };
	GLFWwindow* const Window{ View ? View->getWindow() : nullptr };
	if (!Window)
	{
		return;
	}
	ImGuiIO& Io{ ImGui::GetIO() };
	int WindowWidth{ 0 };
	int WindowHeight{ 0 };
	int BufferWidth{ 0 };
	int BufferHeight{ 0 };
	glfwGetWindowSize(Window, &WindowWidth, &WindowHeight);
	glfwGetFramebufferSize(Window, &BufferWidth, &BufferHeight);
	if (WindowWidth <= 0 || WindowHeight <= 0)
	{
		// a hidden or minimized window (the background test runs) reports no size: the engine's frame is what is drawn
		const cocos2d::Size Frame{ View->getFrameSize() };
		WindowWidth = BufferWidth = static_cast<int>(Frame.width);
		WindowHeight = BufferHeight = static_cast<int>(Frame.height);
	}
	if (WindowWidth <= 0 || WindowHeight <= 0)
	{
		return;
	}
	Io.DisplaySize = ImVec2(static_cast<float>(WindowWidth), static_cast<float>(WindowHeight));
	Io.DisplayFramebufferScale = ImVec2(static_cast<float>(BufferWidth) / WindowWidth, static_cast<float>(BufferHeight) / WindowHeight);
	Io.DeltaTime = std::max(cocos2d::Director::getInstance()->getDeltaTime(), 0.0001f);
	double CursorX{ 0.0 };
	double CursorY{ 0.0 };
	glfwGetCursorPos(Window, &CursorX, &CursorY);
	Io.AddMousePosEvent(static_cast<float>(CursorX), static_cast<float>(CursorY));
	for (int Button = 0; Button < 3; ++Button)
	{
		Io.AddMouseButtonEvent(Button, glfwGetMouseButton(Window, Button) == GLFW_PRESS);
	}
	const bool bFocused{ glfwGetWindowAttrib(Window, GLFW_FOCUSED) != 0 };
	for (const KeyPair& Pair : GPolledKeys)
	{
		Io.AddKeyEvent(Pair.Key, bFocused && glfwGetKey(Window, Pair.Glfw) == GLFW_PRESS);
	}
	Io.AddMouseWheelEvent(0.0f, ScrollY);
	ScrollY = 0.0f;

	ImGui_ImplOpenGL3_NewFrame();
	ImGui::NewFrame();
	if (Draw)
	{
		Draw();
	}
	ImGui::Render();
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
	// no GL::invalidateStateCache() here: it also resets the engine's matrix stack, which is mid-use inside the render queue.
	// The OpenGL3 backend puts back the program, textures, buffers and blending it changed, so the engine's caches stay true.
}
} // namespace game::view::cocos
#else
namespace game::view::cocos
{
ImGuiHost::~ImGuiHost() = default;

bool ImGuiHost::Start(cocos2d::Node*, DrawFunction)
{
	return false;
}

void ImGuiHost::Stop()
{
}

bool ImGuiHost::WantsMouse() const
{
	return false;
}
}

void ImGuiHost::DrawFrame()
{
}
} // namespace game::view::cocos
#endif
