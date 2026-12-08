#include "services/DisplaySettings.h"

#include <algorithm>
#include <cmath>
#include <chrono>

#include "2d/CCFontAtlas.h"
#include "2d/CCFontAtlasCache.h"
#include "cocos2d.h"

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ObjectCast.h"
#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "model/base/Log.h"
#include "services/ConfigRefs.h"
#include "services/ResourceManager.h"
#include "ui/FontAtlasHold.h"
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
#include <commctrl.h>
#include <dwmapi.h>
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")
#endif

#if (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
#include "glfw3.h"
#include "templates/TContainers.h"
#endif

namespace game
{

namespace
{
	FPersistentString DisplayConfig()
	{
		static const FPersistentString Path = config_refs::ResolveId(ids::configs::Display);
		return Path;
	}
	// "Unlimited" still needs a (tiny) interval for the engine.
	constexpr float UnlimitedInterval = 1.0f / 2000.0f;
	// "Auto" fills at most this part of the free desktop area.
	constexpr float AutoScreenShare = 0.9f;

	bool GVerticalSync = true;
	bool GHiddenUntilPlaced = false;
	bool GStayCloaked = false;
	bool GActivateWhenShown = false;
	std::chrono::steady_clock::time_point GShowNotBefore;
	bool GShowScheduled = false;
	bool GFramelessWindow = false;
	PixelSize GFramelessSize = {};
	ETextureQuality GTextureQuality = ETextureQuality::Sd;
	// Any number: names the window subclass that watches the window moves.
	constexpr UINT_PTR MoveWatcherId = 0x7A4C;
	constexpr UINT_PTR FramelessGuardId = 0x7A4D;

	TFunction<void(PixelPoint), UiCallbackInlineSize>& MoveCallback()
	{
		static TFunction<void(PixelPoint), UiCallbackInlineSize> Callback;
		return Callback;
	}

	std::string ReadString(const model::IConfigNode& InConfig, const std::string& InKey, const std::string& InDefault)
	{
		std::string Value;
		if (!InConfig.TryRead(InKey, Value))
		{
			model::Log::Error("DisplaySettings: \"%s\" is missing in %s", InKey.c_str(), std::string(DisplayConfig().View()).c_str());
			return InDefault;
		}
		return Value;
	}

	TArray<int> ReadOptions(const std::string& InKey)
	{
		const model::IConfigNode& Config = GameContext::Get<ConfigReader>().GetConfig(DisplayConfig());
		TArray<int> Options;
		Config.TryRead(InKey, Options);
		if (Options.IsEmpty())
		{
			model::Log::Error("DisplaySettings: \"%s\" is missing in %s", InKey.c_str(), std::string(DisplayConfig().View()).c_str());
			Options.PushBack(0);
		}
		return Options;
	}

	const TArray<int>& FpsOptions()
	{
		static const TArray<int> Options = ReadOptions("fps_options");
		return Options;
	}

	const TArray<int>& MapScaleOptions()
	{
		static const TArray<int> Options = ReadOptions("map_scale_options");
		return Options;
	}

	int NextOption(const TArray<int>& InOptions, const int InValue)
	{
		const auto Found = std::find(InOptions.begin(), InOptions.end(), InValue);
		if (Found == InOptions.end())
		{
			return InOptions.Front();
		}
		const auto Next = std::next(Found);
		return Next != InOptions.end() ? *Next : InOptions.Front();
	}

	void SetVerticalSync(const bool bInEnabled)
	{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
		// The engine's GLFW lives inside libcocos2d.dll; a GLFW call from the game would reach another,
		// uninitialised copy. The WGL extension works on the OpenGL context current on this thread.
		typedef BOOL (WINAPI *SwapIntervalFunction)(int);
		auto SwapInterval = reinterpret_cast<SwapIntervalFunction>(wglGetProcAddress("wglSwapIntervalEXT"));
		if (SwapInterval)
		{
			SwapInterval(bInEnabled ? 1 : 0);
		}
#elif (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
		if (glfwGetCurrentContext())
		{
			glfwSwapInterval(bInEnabled ? 1 : 0);
		}
#else
		(void)bInEnabled;
#endif
	}

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	HWND GameWindow()
	{
		auto View = CheckedCast<cocos2d::GLViewImpl>(cocos2d::Director::getInstance()->getOpenGLView());
		return View ? View->getWin32Window() : nullptr;
	}

	MONITORINFO MonitorOf(HWND InWindow)
	{
		MONITORINFO Info = {};
		Info.cbSize = sizeof(Info);
		GetMonitorInfo(MonitorFromWindow(InWindow, MONITOR_DEFAULTTONEAREST), &Info);
		return Info;
	}

	PixelRect ToPixelRect(const RECT& InRect)
	{
		return { InRect.left, InRect.top, InRect.right, InRect.bottom };
	}

	// The engine's GLFW still believes in a frame: every WM_SIZE makes the engine ask it for a bigger window (client size plus
	// the frame it assumes), which grows the frameless window step by step. Pinning the size here stops that loop.
	LRESULT CALLBACK KeepFramelessSize(HWND InWindow, UINT InMessage, WPARAM InWParam, LPARAM InLParam, UINT_PTR, DWORD_PTR)
	{
		if (InMessage == WM_WINDOWPOSCHANGING && GFramelessWindow)
		{
			WINDOWPOS* const Position = reinterpret_cast<WINDOWPOS*>(InLParam);
			if (!(Position->flags & SWP_NOSIZE))
			{
				Position->cx = GFramelessSize.Width;
				Position->cy = GFramelessSize.Height;
			}
		}
		return DefSubclassProc(InWindow, InMessage, InWParam, InLParam);
	}

	// The engine's GLFW owns the window procedure; a subclass sees the messages first and passes them on.
	LRESULT CALLBACK WatchMoves(HWND InWindow, UINT InMessage, WPARAM InWParam, LPARAM InLParam, UINT_PTR, DWORD_PTR)
	{
		if (InMessage == WM_EXITSIZEMOVE && MoveCallback())
		{
			MoveCallback()(GetWindowPosition());
		}
		return DefSubclassProc(InWindow, InMessage, InWParam, InLParam);
	}
#endif
}

int NextFpsOption(const int InFps)
{
	return NextOption(FpsOptions(), InFps);
}

int NextMapScale(const int InScalePercent)
{
	return NextOption(MapScaleOptions(), InScalePercent);
}

PixelSize ComputeWindowSize(const PixelSize InDesign, const PixelSize InArea)
{
	const float Fit = std::min(static_cast<float>(InArea.Width) / InDesign.Width, static_cast<float>(InArea.Height) / InDesign.Height);
	const float Scale = Fit * AutoScreenShare;
	return { static_cast<int>(InDesign.Width * Scale + 0.5f), static_cast<int>(InDesign.Height * Scale + 0.5f) };
}

void SetVerticalSyncEnabled(const bool bInEnabled)
{
	GVerticalSync = bInEnabled;
	SetVerticalSync(bInEnabled);
}

bool IsVerticalSyncEnabled()
{
	return GVerticalSync;
}

void ApplyFpsLimit(const int InFps)
{
	cocos2d::Director::getInstance()->setAnimationInterval(InFps > 0 ? 1.0f / InFps : UnlimitedInterval);
	SetVerticalSync(GVerticalSync);
}

int GetVerticalSyncInterval()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	// Answers for the OpenGL context current on this thread; the extension may be missing.
	typedef int (WINAPI *GetSwapIntervalFunction)();
	auto GetSwapIntervalExt = reinterpret_cast<GetSwapIntervalFunction>(wglGetProcAddress("wglGetSwapIntervalEXT"));
	return GetSwapIntervalExt ? GetSwapIntervalExt() : -1;
#else
	return -1;
#endif
}

void ApplyMenuFrameRate()
{
	ApplyFpsLimit(MenuFps);
}

PixelSize GetScreenSize()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	const MONITORINFO Info = MonitorOf(GameWindow());
	return { Info.rcMonitor.right - Info.rcMonitor.left, Info.rcMonitor.bottom - Info.rcMonitor.top };
#else
	const cocos2d::Size CurrentSize = cocos2d::Director::getInstance()->getOpenGLView()->getFrameSize();
	return { static_cast<int>(CurrentSize.width), static_cast<int>(CurrentSize.height) };
#endif
}

PixelSize GetWindowClientSize()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	RECT ClientRect = {};
	GetClientRect(GameWindow(), &ClientRect);
	return { ClientRect.right - ClientRect.left, ClientRect.bottom - ClientRect.top };
#else
	const cocos2d::Size CurrentSize = cocos2d::Director::getInstance()->getOpenGLView()->getFrameSize();
	return { static_cast<int>(CurrentSize.width), static_cast<int>(CurrentSize.height) };
#endif
}

PixelRect ComputeBorderlessRect(const PixelSize InWanted, const PixelRect& InScreen)
{
	const int Width = std::min(InWanted.Width, InScreen.Right - InScreen.Left);
	const int Height = std::min(InWanted.Height, InScreen.Bottom - InScreen.Top);
	const int Left = InScreen.Left + (InScreen.Right - InScreen.Left - Width) / 2;
	const int Top = InScreen.Top + (InScreen.Bottom - InScreen.Top - Height) / 2;
	return { Left, Top, Left + Width, Top + Height };
}

PixelSize GetExpectedWindowedSize()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	const MONITORINFO Info = MonitorOf(GameWindow());
	const PixelSize Area = { Info.rcWork.right - Info.rcWork.left, Info.rcWork.bottom - Info.rcWork.top };
#else
	const PixelSize Area = GetScreenSize();
#endif
	// The design size itself: the engine's design resolution follows the window's aspect.
	return ComputeWindowSize({ static_cast<int>(DesignWidth), static_cast<int>(DesignHeight) }, Area);
}

void MoveWindowToPrimaryScreen()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	HWND Window = GameWindow();
	if (!Window)
	{
		return;
	}
	MONITORINFO Info = {};
	Info.cbSize = sizeof(Info);
	// The primary monitor is the one that holds the desktop's origin.
	GetMonitorInfo(MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &Info);
	RECT Outer = {};
	GetWindowRect(Window, &Outer);
	const RECT& Work = Info.rcWork;
	const int Left = Work.left + std::max(0, static_cast<int>((Work.right - Work.left) - (Outer.right - Outer.left)) / 2);
	const int Top = Work.top + std::max(0, static_cast<int>((Work.bottom - Work.top) - (Outer.bottom - Outer.top)) / 2);
	SetWindowPos(Window, nullptr, Left, Top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
#endif
}

namespace
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	// Not through GLFW: the engine's copy has no way to drop the frame, and a size set through it adds the frame back.
	void RestoreWindowFrame()
	{
		HWND Window = GameWindow();
		if (!GFramelessWindow || !Window)
		{
			return;
		}
		GFramelessWindow = false;
		const LONG_PTR Style = GetWindowLongPtr(Window, GWL_STYLE);
		SetWindowLongPtr(Window, GWL_STYLE, (Style & ~static_cast<LONG_PTR>(WS_POPUP)) | WS_OVERLAPPEDWINDOW);
		SetWindowPos(Window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
	}
#endif

	void ApplyWindowModeNow(const EWindowMode InMode, const std::optional<PixelPoint>& InPosition)
	{
		// Through the engine's view: it drives the GLFW copy inside libcocos2d.dll, which keeps its idea of the
		// Window (frame, size) right. Changing the Window behind its back makes the two fight over the size.
		auto View = CheckedCast<cocos2d::GLViewImpl>(cocos2d::Director::getInstance()->getOpenGLView());
		if (!View)
		{
			return;
		}
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
		if (InMode != EWindowMode::BorderlessWindow)
		{
			RestoreWindowFrame();
		}
#endif
		if (InMode == EWindowMode::BorderlessWindow)
		{
			ResizeBorderlessWindow(GetExpectedWindowedSize());
			return;
		}
		if (InMode == EWindowMode::Borderless)
		{
			if (!View->isFullscreen())
			{
				View->setFullscreen();
			}
			return;
		}

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
		// The screen the Window is on now: a bigger Window may reach over to another one.
		HWND Window = GameWindow();
		const RECT Work = MonitorOf(Window).rcWork;
#endif

		const PixelSize Client = GetExpectedWindowedSize();
		View->setWindowed(Client.Width, Client.Height);

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
		if (InPosition)
		{
			MoveWindowTo(*InPosition);
			return;
		}
		// Only moved, not resized: the Window stays whole on its screen.
		RECT Outer = {};
		GetWindowRect(Window, &Outer);
		const int Left = Work.left + std::max(0, static_cast<int>((Work.right - Work.left) - (Outer.right - Outer.left)) / 2);
		const int Top = Work.top + std::max(0, static_cast<int>((Work.bottom - Work.top) - (Outer.bottom - Outer.top)) / 2);
		SetWindowPos(Window, nullptr, Left, Top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#else
		(void)InPosition;
#endif
	}
}

void ResizeBorderlessWindow(const PixelSize InSize)
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	auto View = CheckedCast<cocos2d::GLViewImpl>(cocos2d::Director::getInstance()->getOpenGLView());
	HWND Window = GameWindow();
	if (!View || !Window)
	{
		return;
	}
	if (View->isFullscreen())
	{
		View->setWindowed(InSize.Width, InSize.Height);
	}
	const PixelRect Rect = ComputeBorderlessRect(InSize, ToPixelRect(MonitorOf(Window).rcMonitor));
	const LONG_PTR Style = GetWindowLongPtr(Window, GWL_STYLE);
	SetWindowLongPtr(Window, GWL_STYLE, (Style & ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW)) | WS_POPUP);
	GFramelessSize = { Rect.Right - Rect.Left, Rect.Bottom - Rect.Top };
	GFramelessWindow = true;
	SetWindowSubclass(Window, KeepFramelessSize, FramelessGuardId, 0);
	SetWindowPos(Window, nullptr, Rect.Left, Rect.Top, Rect.Right - Rect.Left, Rect.Bottom - Rect.Top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#else
	(void)InSize;
#endif
}

bool IsGameWindowFrameless()
{
	return GFramelessWindow;
}

PixelRect ComputeSplashRect(const PixelSize InSize, const PixelRect& InWorkArea)
{
	const int Width = std::min(InSize.Width, InWorkArea.Right - InWorkArea.Left);
	const int Height = std::min(InSize.Height, InWorkArea.Bottom - InWorkArea.Top);
	const int Left = InWorkArea.Left + (InWorkArea.Right - InWorkArea.Left - Width) / 2;
	const int Top = InWorkArea.Top + (InWorkArea.Bottom - InWorkArea.Top - Height) / 2;
	return { Left, Top, Left + Width, Top + Height };
}

PixelSize GetSplashSize(const int InWidth)
{
	return { InWidth, static_cast<int>(InWidth * DesignHeight / DesignWidth + 0.5f) };
}

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
namespace
{
	HHOOK GCloakHook = nullptr;

	void SetCloaked(const HWND InWindow, const BOOL bInCloaked)
	{
		DwmSetWindowAttribute(InWindow, DWMWA_CLOAK, &bInCloaked, sizeof(bInCloaked));
	}

	// The engine's GLFW is linked into libcocos2d.dll, so a GLFW_VISIBLE hint from here never reaches it.
	// WM_SHOWWINDOW arrives before a window first becomes visible; DWM ignores a cloak set during creation.
	LRESULT CALLBACK CloakNewWindows(const int InCode, const WPARAM InWParam, const LPARAM InLParam)
	{
		const CWPSTRUCT* const Message = reinterpret_cast<const CWPSTRUCT*>(InLParam);
		if (InCode == HC_ACTION && Message->message == WM_SHOWWINDOW && Message->wParam
			&& !(GetWindowLongPtrW(Message->hwnd, GWL_STYLE) & WS_CHILD))
		{
			SetCloaked(Message->hwnd, TRUE);
		}
		return CallNextHookEx(GCloakHook, InCode, InWParam, InLParam);
	}
}
#endif

void SetNextGameWindowStartsHidden(const bool bInStartsHidden)
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	if (bInStartsHidden && !GCloakHook)
	{
		GCloakHook = SetWindowsHookExW(WH_CALLWNDPROC,CloakNewWindows, nullptr, GetCurrentThreadId());
	}
#else
	(void)bInStartsHidden;
#endif
}

void StopCloakingNewWindows()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	if (GCloakHook)
	{
		UnhookWindowsHookEx(GCloakHook);
		GCloakHook = nullptr;
	}
#endif
}

void KeepGameWindowCloaked()
{
	StopCloakingNewWindows();
	GStayCloaked = true;
}

void HideGameWindowUntilPlaced(const bool bInActivateWhenShown, const float InMinHiddenSeconds)
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	StopCloakingNewWindows();
	if (HWND Window = GameWindow())
	{
		// Stays cloaked until it is placed and drawn: Windows or GLFW may show it on the way (first ShowWindow of the process).
		SetCloaked(Window, TRUE);
		ShowWindow(Window, SW_HIDE);
		GHiddenUntilPlaced = true;
		GActivateWhenShown = bInActivateWhenShown;
		GShowNotBefore = std::chrono::steady_clock::now()
			+ std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<float>(std::max(0.0f, InMinHiddenSeconds)));
	}
#else
	(void)bInActivateWhenShown;
	(void)InMinHiddenSeconds;
#endif
}

bool IsGameWindowHiddenUntilPlaced()
{
	return GHiddenUntilPlaced;
}

void ShowPlacedGameWindow()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	HWND Window = GameWindow();
	GShowScheduled = false;
	if (!GHiddenUntilPlaced || !Window)
	{
		return;
	}
	GHiddenUntilPlaced = false;
	ShowWindow(Window, GActivateWhenShown ? SW_SHOW : SW_SHOWNA);
	if (GActivateWhenShown)
	{
		SetForegroundWindow(Window);
	}
	// Uncloaked a frame later, once the placed window has drawn its first frame.
	cocos2d::Director::getInstance()->getScheduler()->schedule([](float)
	{
		HWND Shown = GameWindow();
		if (Shown && !GStayCloaked)
		{
			SetCloaked(Shown, FALSE);
		}
	}, &GHiddenUntilPlaced, 0.0f, 0, 0.0f, false, "tanks_uncloak_game_window");
	cocos2d::Director::getInstance()->getEventDispatcher()->dispatchCustomEvent(GameWindowShownEvent);
#endif
}

void ApplyWindowMode(const EWindowMode InMode, const std::optional<PixelPoint>& InPosition)
{
	ApplyWindowModeNow(InMode, InPosition);
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	if (!GHiddenUntilPlaced || GShowScheduled || !GameWindow())
	{
		return;
	}
	const float Wait = std::chrono::duration<float>(GShowNotBefore - std::chrono::steady_clock::now()).count();
	if (Wait <= 0.0f)
	{
		ShowPlacedGameWindow();
		return;
	}
	GShowScheduled = true;
	cocos2d::Director::getInstance()->getScheduler()->schedule([](float) { ShowPlacedGameWindow(); }, &GShowScheduled, 0.0f, 0, Wait, false,
		"tanks_show_game_window");
#endif
}

PixelPoint KeepWindowInArea(const PixelPoint InPosition, const PixelSize InWindow, const PixelRect& InArea)
{
	const int X = std::max(InArea.Left, std::min(InPosition.X, InArea.Right - InWindow.Width));
	const int Y = std::max(InArea.Top, std::min(InPosition.Y, InArea.Bottom - InWindow.Height));
	return { X, Y };
}

PixelPoint GetWindowPosition()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	RECT Outer = {};
	GetWindowRect(GameWindow(), &Outer);
	return { Outer.left, Outer.top };
#else
	return { 0, 0 };
#endif
}

void MoveWindowTo(const PixelPoint InPosition)
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	HWND Window = GameWindow();
	if (!Window)
	{
		return;
	}
	RECT Outer = {};
	GetWindowRect(Window, &Outer);
	const PixelSize OuterSize = { Outer.right - Outer.left, Outer.bottom - Outer.top };
	// The screen the saved place is on; a screen that is gone gives the nearest one.
	const RECT Wanted = { InPosition.X, InPosition.Y, InPosition.X + OuterSize.Width, InPosition.Y + OuterSize.Height };
	MONITORINFO Info = {};
	Info.cbSize = sizeof(Info);
	GetMonitorInfo(MonitorFromRect(&Wanted, MONITOR_DEFAULTTONEAREST), &Info);
	const PixelPoint Corner = KeepWindowInArea(InPosition, OuterSize, ToPixelRect(Info.rcWork));
	SetWindowPos(Window, nullptr, Corner.X, Corner.Y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#else
	(void)InPosition;
#endif
}

void WatchWindowMoves(const TFunction<void(PixelPoint), UiCallbackInlineSize>& InOnMoved)
{
	MoveCallback() = InOnMoved;
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	if (HWND Window = GameWindow())
	{
		SetWindowSubclass(Window, WatchMoves, MoveWatcherId, 0);
	}
#endif
}

const TextureQualityConfig& GetTextureQualityConfig()
{
	static const TextureQualityConfig Config = []()
	{
		const model::IConfigNode& Values = GameContext::Get<ConfigReader>().GetConfig(DisplayConfig());
		TextureQualityConfig Result;
		Result.SdFolder = ReadString(Values, "sd_texture_folder", "textures/");
		Result.HdFolder = ReadString(Values, "hd_texture_folder", Result.SdFolder);
		Result.HdScale = Values.GetValueOr("hd_content_scale", 1.0f);
		Result.ContentScale = Values.GetValueOr("content_scale", Result.HdScale);
		return Result;
	}();
	return Config;
}

const ArtStyleDef& GetArtStyleDef(const int InStyle)
{
	static const TArray<ArtStyleDef> Styles = []()
	{
		TArray<ArtStyleDef> Result;
		const model::IConfigNode& Values = GameContext::Get<ConfigReader>().GetConfig(DisplayConfig());
		if (const model::IConfigNode* const List = Values.FindChild("art_styles"))
		{
			for (size_t Index = 0; Index < List->GetItemCount(); ++Index)
			{
				const model::IConfigNode& Entry = *List->GetItem(Index);
				ArtStyleDef Style;
				Style.Textures = Entry.GetValueOr("hd_textures", true) ? ETextureQuality::Hd : ETextureQuality::Sd;
				Style.bSmooth = Entry.GetValueOr("smooth", Style.bSmooth);
				Style.bWallMerge = Entry.GetValueOr("wall_merge", Style.bWallMerge);
				Style.bTilt = Entry.GetValueOr("tilt", Style.bTilt);
				Style.bShadows = Entry.GetValueOr("shadows", Style.bShadows);
				Style.bWallSides = Entry.GetValueOr("wall_sides", Style.bWallSides);
				Style.bWallRise = Entry.GetValueOr("wall_rise", Style.bWallRise);
				Result.PushBack(Style);
			}
		}
		if (Result.Size() != static_cast<size_t>(ArtStyleCount))
		{
			model::Log::Error("DisplaySettings: art_styles must list %d styles", ArtStyleCount);
			Result.Resize(static_cast<size_t>(ArtStyleCount));
		}
		return Result;
	}();
	return Styles[static_cast<size_t>(std::clamp(InStyle, 0, ArtStyleCount - 1))];
}

const std::string& TextureQualityConfig::GetFolder(const ETextureQuality InQuality) const
{
	switch (InQuality)
	{
	case ETextureQuality::Hd:
		return HdFolder;
	default:
		return SdFolder;
	}
}

float TextureQualityConfig::GetScale(const ETextureQuality InQuality) const
{
	switch (InQuality)
	{
	case ETextureQuality::Hd:
		return HdScale;
	default:
		return 1.0f;
	}
}

int TextureQualityConfig::GetUpscale(const ETextureQuality InQuality) const
{
	return std::max(1, static_cast<int>(std::lround(ContentScale / GetScale(InQuality))));
}

std::string MapAtlasPath(const std::string_view InAtlas, const ETextureQuality InQuality, const TextureQualityConfig& InConfig)
{
	const std::string_view Sd = InConfig.SdFolder;
	if (InQuality == ETextureQuality::Sd || InAtlas.substr(0, Sd.size()) != Sd)
	{
		return std::string(InAtlas);
	}
	return InConfig.GetFolder(InQuality) + std::string(InAtlas.substr(Sd.size()));
}

std::string MapAtlasPath(const std::string_view InAtlas, const bool bInHd, const TextureQualityConfig& InConfig)
{
	return MapAtlasPath(InAtlas, bInHd ? ETextureQuality::Hd : ETextureQuality::Sd, InConfig);
}

void ApplyTextureQuality(const ETextureQuality InQuality)
{
	const float Scale = GetTextureQualityConfig().ContentScale;
	const bool bScaleChanged = cocos2d::Director::getInstance()->getContentScaleFactor() != Scale;
	const bool bChanged = GTextureQuality != InQuality || bScaleChanged;
	GTextureQuality = InQuality;
	if (!bChanged)
	{
		return;
	}
	if (!bScaleChanged)
	{
		GameContext::Get<ResourceManager>().ReloadAtlases();
		return;
	}
	// Frames are read in pixels and turned into points by the content scale, so it changes before the reload.
	cocos2d::Director::getInstance()->setContentScaleFactor(Scale);
	// Font atlases are rasterized at the content scale but cached by font and size only. The engine purge hands live labels
	// their old atlas back while it is still cached, so labels take a fresh one on the event, once the cache is empty.
	// The hold outlives the purge, so an atlas in use is deleted only after the labels have switched.
	view::cocos::FontAtlasHold AtlasesInUse;
	cocos2d::EventDispatcher* const Dispatcher = cocos2d::Director::getInstance()->getEventDispatcher();
	Dispatcher->dispatchCustomEvent(ContentScaleChangingEvent, &AtlasesInUse);
	cocos2d::FontAtlasCache::purgeCachedData();
	Dispatcher->dispatchCustomEvent(ContentScaleChangedEvent);
	GameContext::Get<ResourceManager>().ReloadAtlases();
}

void ApplyTextureQualitySetting(const int InSetting)
{
	ApplyTextureQuality(static_cast<ETextureQuality>(std::clamp(InSetting, 0, TextureQualityCount - 1)));
}

ETextureQuality GetTextureQuality()
{
	return GTextureQuality;
}

void ApplyHdTextures(const bool bInHd)
{
	ApplyTextureQuality(bInHd ? ETextureQuality::Hd : ETextureQuality::Sd);
}

bool IsHdTextures()
{
	return GTextureQuality != ETextureQuality::Sd;
}

} // namespace game
