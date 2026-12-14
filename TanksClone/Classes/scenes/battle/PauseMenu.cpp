#include "scenes/battle/PauseMenu.h"

#include "core/BuildInfo.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/objects/Vehicle.h"
#include "scenes/battle/BattleCommon.h"
#include "services/AudioManager.h"
#include "services/InputManager.h"
#include "services/StringsManager.h"
#include "ui/HoverManager.h"
#include "services/MusicManager.h"
#include "templates/TStoredString.h"
#include "ui/MenuBuilder.h"
#include "ui/SettingsPanel.h"
#include "ui/Widgets.h"

namespace game::view::cocos
{
void PauseMenu::Reset()
{
	if (bPaused)
	{
		GameContext::Get<InputManager>().SetSlotHandler(nullptr);
		cocos2d::Director::getInstance()->resume();
		bPaused = false;
		GameContext::Get<MusicManager>().SetPaused(false);
	}
}

void PauseMenu::Toggle()
{
	SetPaused(!bPaused);
}

void PauseMenu::SetPaused(const bool bInPaused)
{
	if (bInPaused == bPaused)
	{
		return;
	}
	bPaused = bInPaused;
	GameContext::Get<AudioManager>().Play(ids::sounds::Pause);
	GameContext::Get<MusicManager>().SetPaused(bPaused);

	if (bPaused)
	{
		// A device that joins or is lost while the menu is open changes the co-op button at once.
		GameContext::Get<InputManager>().SetSlotHandler([this](const model::SlotChange&)
			{
				// An open question is not replaced under the player's finger.
				if (bPaused && PauseOverlay && !bConfirming)
				{
					ShowPauseMenu("coop");
				} });
		ShowPauseMenu();
		cocos2d::Director* const Director = cocos2d::Director::getInstance();
		const float Interval{ Director->getAnimationInterval() };
		Director->pause();
		// pause() drops to 4 frames a second; a held button's ring has to move smoothly.
		Director->setAnimationInterval(Interval);
	}
	else
	{
		GameContext::Get<InputManager>().SetSlotHandler(nullptr);
		// Listening belongs to the pause menu: playing on with it open would join a device with nothing on screen.
		GameContext::Get<InputManager>().CancelJoin();
		cocos2d::Director::getInstance()->resume();
		HideLayers();
	}
}

void PauseMenu::HideLayers()
{
	bConfirming = false;
	for (cocos2d::Node** Layer : { &PauseOverlay, &OptionsOverlay })
	{
		if (*Layer)
		{
			GameContext::Get<HoverManager>().PopModal(*Layer);
			(*Layer)->removeFromParent();
			*Layer = nullptr;
		}
	}
}

void PauseMenu::ShowConfirm(const std::string_view InMenuId, const TFunction<void(), UiCallbackInlineSize>& InOnYes)
{
	HideLayers();
	MenuBindings Bindings;
	Bindings.Actions = {
		{ "yes", InOnYes },
		{ "no", [this]()
			{
				ShowPauseMenu();
			} }
	};
	bConfirming = true;
	PauseOverlay = widgets::Overlay::CreateFromMenu(InMenuId, Bindings);
	Context.Host->addChild(PauseOverlay, ZOverlay);
	GameContext::Get<HoverManager>().PushModal(PauseOverlay);
}

void PauseMenu::ShowPauseMenu(const std::string& InFocusId)
{
	HideLayers();
	MenuBindings Bindings;
	Bindings.Conditions = {
		{ "from_editor", [this]()
			{
				return Context.bFromEditor;
			} },
		{ "from_menu", [this]()
			{
				return !Context.bFromEditor;
			} }
	};
	Bindings.Actions = {
		{ "resume", [this]()
			{
				SetPaused(false);
			} },
		{ "options", [this]()
			{
				ShowOptions();
			} },
		{ "restart", [this]()
			{
				ShowConfirm(ids::menus::ConfirmRestart, [this]()
					{ Context.Restart(); });
			} },
		{ "leave", [this]()
			{
				if (Context.bFromEditor)
				{
					Context.Leave();
					return;
				}
				ShowConfirm(ids::menus::ConfirmLeave, [this]()
					{ Context.Leave(); });
			} }
	};
	Bindings.FocusId = InFocusId;
	TArray<std::pair<std::string, TFunction<void(), UiCallbackInlineSize>>> Extra = *Context.ExtraButtons;
	if constexpr (bHasDebugTools)
	{
		Vehicle* const Player = Context.GetPlayer();
		if (Player && Context.bAllowCheats)
		{
			// Cheats are buffs on the player; each press flips one and the pause menu is drawn again with the new state.
			const auto Label = [](const char* const InName, const bool bInOn)
			{
				return std::string(InName) + (bInOn ? ": on" : ": off");
			};
			Extra.EmplaceBack(Label("Invulnerable", Player->IsCheatInvulnerable()), [this]()
				{
					if (Vehicle* const Current = Context.GetPlayer())
					{
						Current->SetCheatInvulnerable(!Current->IsCheatInvulnerable());
					}
					ShowPauseMenu(); });
			Extra.EmplaceBack(Label("Auto AI", Context.IsAutoAi()), [this]()
				{
					Context.SetAutoAi(!Context.IsAutoAi());
					ShowPauseMenu(); });
			// Debug game speed: each press goes 1x, 2x, 4x, 0.5x and back; the engine's time scale carries it (the pause itself stops the director).
			const float Speed{ cocos2d::Director::getInstance()->getScheduler()->getTimeScale() };
			Extra.EmplaceBack("Speed: " + std::to_string(static_cast<int>(Speed * 10.0f + 0.5f) / 10) + (static_cast<int>(Speed * 10.0f + 0.5f) % 10 ? ".5" : "") + "x", []()
				{
					cocos2d::Scheduler* const Scheduler = cocos2d::Director::getInstance()->getScheduler();
					const float Current{ Scheduler->getTimeScale() };
					Scheduler->setTimeScale(Current < 0.9f ? 1.0f : (Current < 1.9f ? 2.0f : (Current < 3.9f ? 4.0f : 0.5f))); });
		}
	}
	if (const std::string Caption = Context.ProfileCaption ? Context.ProfileCaption() : std::string(); !Caption.empty())
	{
		Extra.EmplaceBack(Caption, [this]()
			{
				Context.NextProfile();
				// The focus stays on this button (the last of the extra ones), so it can be pressed again.
				ShowPauseMenu("extra"); });
	}
	Bindings.Slots["extra_pause"] = Extra;
	// The co-op button (docs/UX_COOP_JOIN.md): adds player 2, waits for their device, or removes them. Its text follows the state.
	InputManager& Input{ GameContext::Get<InputManager>() };
	const StringsManager& Strings{ GameContext::Get<StringsManager>() };
	const bool bHasSecond{ Input.IsSlotTaken(1) };
	TArray<std::pair<std::string, TFunction<void(), UiCallbackInlineSize>>> Coop;
	Coop.EmplaceBack(Strings.GetString(bHasSecond ? "COOP_REMOVE" : (Input.IsJoining() ? "COOP_LISTENING" : "COOP_ADD")), [this, bHasSecond]()
		{
			InputManager& Manager{ GameContext::Get<InputManager>() };
			if (bHasSecond)
			{
				// Freeing the slot tells the slot handler, which draws the menu again.
				ShowConfirm(ids::menus::ConfirmRemove, [this]()
					{
						GameContext::Get<InputManager>().UnbindSlot(1);
						// The slot handler leaves an open question alone, so this closes it.
						ShowPauseMenu("coop"); });
				return;
			}
			Manager.ToggleJoin();
			ShowPauseMenu("coop"); });
	Bindings.Slots["coop_pause"] = Coop;
	PauseOverlay = widgets::Overlay::CreateFromMenu(ids::menus::Pause, Bindings);
	Context.Host->addChild(PauseOverlay, ZOverlay);
	GameContext::Get<HoverManager>().PushModal(PauseOverlay);
}

void PauseMenu::ShowOptions()
{
	HideLayers();
	OptionsOverlay = widgets::Overlay::CreateEmpty();
	OptionsOverlay->addChild(SettingsPanel::create(SettingsPanel::Place::Level, [this]()
		{ ShowPauseMenu(); }, [this]()
		{ ShowOptions(); }));
	OptionsOverlay->addChild(widgets::CreateControlHints(true), 1);
	Context.Host->addChild(OptionsOverlay, ZOverlay);
	GameContext::Get<HoverManager>().PushModal(OptionsOverlay);
}

void PauseMenu::OnBackKey()
{
	if (OptionsOverlay || bConfirming)
	{
		ShowPauseMenu();
		return;
	}
	Toggle();
}
} // namespace game::view::cocos
