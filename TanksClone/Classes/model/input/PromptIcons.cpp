#include "model/input/PromptIcons.h"

#include <cctype>

namespace game::model
{
namespace
{
	const char* KeyFrame(const Key InKey)
	{
		switch (InKey)
		{
		case Key::Up:
			return "keyboard_arrow_up";
		case Key::Down:
			return "keyboard_arrow_down";
		case Key::Left:
			return "keyboard_arrow_left";
		case Key::Right:
			return "keyboard_arrow_right";
		case Key::Enter:
			return "keyboard_enter";
		case Key::KeypadEnter:
			return "keyboard_enter";
		case Key::Escape:
			return "keyboard_escape";
		case Key::Tab:
			return "keyboard_tab";
		case Key::Space:
			return "keyboard_space";
		case Key::Backspace:
			return "keyboard_backspace";
		case Key::Shift:
			return "keyboard_shift";
		case Key::Ctrl:
			return "keyboard_ctrl";
		default:
			return nullptr;
		}
	}

	std::string LetterOrDigitFrame(const Key InKey)
	{
		if (InKey >= Key::A && InKey <= Key::Z)
		{
			return std::string("keyboard_") + static_cast<char>('a' + (static_cast<int>(InKey) - static_cast<int>(Key::A)));
		}
		if (InKey >= Key::Digit0 && InKey <= Key::Digit9)
		{
			return std::string("keyboard_") + static_cast<char>('0' + (static_cast<int>(InKey) - static_cast<int>(Key::Digit0)));
		}
		if (InKey >= Key::F1 && InKey <= Key::F12)
		{
			return "keyboard_f" + std::to_string(static_cast<int>(InKey) - static_cast<int>(Key::F1) + 1);
		}
		return {};
	}

	/** Names of the face buttons: A B X Y, then the two shoulders, back, start, d-pad directions, two triggers. */
	std::string PadFrame(const PadButton InButton, const PadFamily InFamily)
	{
		const bool bFace{ InButton >= PadButton::A && InButton <= PadButton::Y };
		const char Face{ bFace ? "abxy"[static_cast<int>(InButton) - static_cast<int>(PadButton::A)] : '\0' };
		switch (InFamily)
		{
		case PadFamily::Xbox:
			switch (InButton)
			{
			case PadButton::LeftShoulder:
				return "xbox_lb";
			case PadButton::RightShoulder:
				return "xbox_rb";
			case PadButton::LeftTrigger:
				return "xbox_lt";
			case PadButton::RightTrigger:
				return "xbox_rt";
			case PadButton::Back:
				return "xbox_button_view";
			case PadButton::Start:
				return "xbox_button_menu";
			default:
				break;
			}
			if (bFace)
			{
				return std::string("xbox_button_") + Face;
			}
			break;
		case PadFamily::PlayStation:
			switch (InButton)
			{
			case PadButton::A:
				return "playstation_button_cross";
			case PadButton::B:
				return "playstation_button_circle";
			case PadButton::X:
				return "playstation_button_square";
			case PadButton::Y:
				return "playstation_button_triangle";
			case PadButton::LeftShoulder:
				return "playstation_trigger_l1";
			case PadButton::RightShoulder:
				return "playstation_trigger_r1";
			case PadButton::LeftTrigger:
				return "playstation_trigger_l2";
			case PadButton::RightTrigger:
				return "playstation_trigger_r2";
			case PadButton::Back:
				return "playstation4_button_share";
			case PadButton::Start:
				return "playstation4_button_options";
			default:
				break;
			}
			break;
		case PadFamily::Switch:
			switch (InButton)
			{
			case PadButton::LeftShoulder:
				return "switch_button_l";
			case PadButton::RightShoulder:
				return "switch_button_r";
			case PadButton::LeftTrigger:
				return "switch_button_zl";
			case PadButton::RightTrigger:
				return "switch_button_zr";
			case PadButton::Back:
				return "switch_button_minus";
			case PadButton::Start:
				return "switch_button_plus";
			default:
				break;
			}
			if (bFace)
			{
				return std::string("switch_button_") + Face;
			}
			break;
		case PadFamily::SteamDeck:
			switch (InButton)
			{
			case PadButton::LeftShoulder:
				return "steamdeck_button_l1";
			case PadButton::RightShoulder:
				return "steamdeck_button_r1";
			case PadButton::LeftTrigger:
				return "steamdeck_button_l2";
			case PadButton::RightTrigger:
				return "steamdeck_button_r2";
			case PadButton::Back:
				return "steamdeck_button_view";
			case PadButton::Start:
				return "steamdeck_button_options";
			default:
				break;
			}
			if (bFace)
			{
				return std::string("steamdeck_button_") + Face;
			}
			break;
		default:
			return {};
		}
		return {};
	}

	/** The d-pad pictures are named the same in every family. */
	std::string DPadFrame(const PadButton InButton, const std::string& InPrefix)
	{
		switch (InButton)
		{
		case PadButton::DPadUp:
			return InPrefix + "_dpad_up";
		case PadButton::DPadDown:
			return InPrefix + "_dpad_down";
		case PadButton::DPadLeft:
			return InPrefix + "_dpad_left";
		case PadButton::DPadRight:
			return InPrefix + "_dpad_right";
		default:
			return {};
		}
	}

	const char* FamilyPrefix(const PadFamily InFamily)
	{
		switch (InFamily)
		{
		case PadFamily::Xbox:
			return "xbox";
		case PadFamily::PlayStation:
			return "playstation";
		case PadFamily::Switch:
			return "switch";
		case PadFamily::SteamDeck:
			return "steamdeck";
		default:
			return nullptr;
		}
	}
} // namespace

PadFamily PadFamilyFromName(const std::string_view InName)
{
	std::string Lower(InName);
	for (char& Letter : Lower)
	{
		Letter = static_cast<char>(std::tolower(static_cast<unsigned char>(Letter)));
	}
	const auto Has = [&Lower](const char* const InPart)
	{ return Lower.find(InPart) != std::string::npos; };
	// SDL names a DualShock 4 just "Wireless Controller"; other pads that end in it are matched by their brand first.
	if (Has("xbox") || Has("xinput") || Has("microsoft"))
	{
		return PadFamily::Xbox;
	}
	if (Has("steam deck") || Has("steam controller") || Has("steam virtual"))
	{
		return PadFamily::SteamDeck;
	}
	if (Has("dualshock") || Has("dualsense") || Has("playstation") || Has("ps3") || Has("ps4") || Has("ps5") || Lower == "wireless controller")
	{
		return PadFamily::PlayStation;
	}
	if (Has("nintendo") || Has("joy-con") || Has("joycon") || Has("switch") || Has("pro controller"))
	{
		return PadFamily::Switch;
	}
	return PadFamily::Xbox;
}

std::string GetPromptFrame(const InputButton& InButton, const PadFamily InFamily)
{
	if (InButton.Device == InputDevice::Keyboard)
	{
		const Key Code{ static_cast<Key>(InButton.Code) };
		if (const char* const Named = KeyFrame(Code))
		{
			return Named;
		}
		return LetterOrDigitFrame(Code);
	}
	const PadButton Code{ static_cast<PadButton>(InButton.Code) };
	if (const char* const Prefix = FamilyPrefix(InFamily))
	{
		if (std::string Dpad = DPadFrame(Code, Prefix); !Dpad.empty())
		{
			return Dpad;
		}
	}
	return PadFrame(Code, InFamily);
}

} // namespace game::model
