#pragma once

#include <string>
#include <string_view>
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

/** Guesses the look of a pad's prompts from the name its backend reports; an unknown pad gets the Xbox layout (XInput-style). */
PadFamily PadFamilyFromName(std::string_view InName);

/**
 * Name of the prompt sprite for a button (for example "xbox_button_a", "keyboard_enter").
 * Empty when the pack has no picture for it: the view then shows the button's text label instead.
 */
std::string GetPromptFrame(const InputButton& InButton, PadFamily InFamily);
} // namespace game::model
