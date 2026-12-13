#pragma once

#include <cstddef>
#include <string_view>

namespace game::model
{
/** Players the game can carry at once: the main player, up to three more (local co-op, an AI ally, a remote peer). */
constexpr std::size_t MaxPlayerSlots{ 4 };

/** Who drives a slot's tank. A dropped remote peer becomes a Bot in place, the tank keeps playing. */
enum class PlayerControl
{
	Human,
	Bot,
	Remote
};

/** Object name of a slot's tank: slot 0 keeps "PLAYER" so levels and replays stay valid. Empty past the last slot. */
constexpr std::string_view PlayerNameFor(const std::size_t InSlot)
{
	constexpr std::string_view Names[MaxPlayerSlots] = { "PLAYER", "PLAYER2", "PLAYER3", "PLAYER4" };
	return InSlot < MaxPlayerSlots ? Names[InSlot] : std::string_view();
}

/** The slot a tank name belongs to, or MaxPlayerSlots when it is not a player's name. */
constexpr std::size_t SlotOfPlayerName(const std::string_view InName)
{
	for (std::size_t Slot = 0; Slot < MaxPlayerSlots; ++Slot)
	{
		if (InName == PlayerNameFor(Slot))
		{
			return Slot;
		}
	}
	return MaxPlayerSlots;
}
}
