#pragma once

#include <string>
#include <utility>

#include "cocos2d.h"

#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game
{
class Vehicle;
} // namespace game

namespace game::view::cocos
{
/** What the pause menu asks of the game scene. */
struct PauseContext
{
	cocos2d::Node* Host{ nullptr };
	const TArray<std::pair<std::string, TFunction<void(), UiCallbackInlineSize>>>* ExtraButtons = nullptr;
	bool bFromEditor{ false };
	bool bAllowCheats{ false };
	/** The guest's profile line; empty when there is none to choose. */
	TFunction<std::string(), UiCallbackInlineSize> ProfileCaption;
	TFunction<void(), UiCallbackInlineSize> NextProfile;
	TFunction<Vehicle*(), UiCallbackInlineSize> GetPlayer;
	TFunction<bool(), UiCallbackInlineSize> IsAutoAi;
	TFunction<void(bool), UiCallbackInlineSize> SetAutoAi;
	TFunction<void(), UiCallbackInlineSize> Restart;
	TFunction<void(), UiCallbackInlineSize> Leave;
};

/** The pause of a level: its menu, the options inside it and the debug cheats. */
class PauseMenu
{
public:
	void Init(const PauseContext& InContext) { Context = InContext; }
	bool IsPaused() const { return bPaused; }
	void SetPaused(bool bInPaused);
	void Toggle();
	/** The back key: out of the options, else pause on or off. */
	void OnBackKey();
	/** Lets the engine run again when the scene is left while paused. */
	void Reset();

private:
	void ShowPauseMenu(const std::string& InFocusId = std::string());
	/** Asks before an action that throws progress away; "no" and Back return to the pause menu. */
	void ShowConfirm(std::string_view InMenuId, const TFunction<void(), UiCallbackInlineSize>& InOnYes);
	void ShowOptions();
	void HideLayers();

	PauseContext Context;
	cocos2d::Node* PauseOverlay{ nullptr };
	cocos2d::Node* OptionsOverlay{ nullptr };
	bool bPaused{ false };
	bool bConfirming{ false };
};
} // namespace game::view::cocos
