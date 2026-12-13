#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace game::model
{
/** What a controller (keys, the bot, an AI, a script, a replay) can tell a tank to do. Saved in replays: append only. */
enum class ECommandType
{
	Undefined = 0,
	MoveForward,
	MoveBack,
	MoveLeft,
	MoveRight,
	Stop,
	Shoot,
	StartFiring,
	StopFiring,
	UseAbility,
	SwitchWeapon,
	SlowMotion,
	Count
};

inline constexpr std::array<std::string_view, static_cast<std::size_t>(ECommandType::Count)> CommandNames = {
	"undefined", "move_forward", "move_back", "move_left", "move_right", "stop", "shoot", "start_firing", "stop_firing", "use_ability", "switch_weapon", "slow_motion"
};

inline std::string_view GetCommandName(const ECommandType InCommand)
{
	const auto Index{ static_cast<std::size_t>(InCommand) };
	return Index < CommandNames.size() ? CommandNames[Index] : CommandNames[0];
}

inline ECommandType FindCommand(const std::string_view InName)
{
	for (std::size_t Index = 0; Index < CommandNames.size(); ++Index)
	{
		if (CommandNames[Index] == InName)
		{
			return static_cast<ECommandType>(Index);
		}
	}
	return ECommandType::Undefined;
}
} // namespace game::model
