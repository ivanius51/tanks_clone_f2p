#pragma once

#include <string>
#include "model/input/InputTypes.h"

namespace game::model
{
/** The look of the gamepad prompts (Kenney Input Prompts families). */
enum class PadFamily
{
	Xbox,
	PlayStation,
	Switch,
	SteamDeck,
	Generic,
	Count
};

/**
 * Name of the prompt sprite for a button (for example "xbox_button_a", "keyboard_enter").
 * Empty when the pack has no picture for it: the view then shows the button's text label instead.
 */
std::string GetPromptFrame(const InputButton& InButton, PadFamily InFamily);
} // namespace game::model
