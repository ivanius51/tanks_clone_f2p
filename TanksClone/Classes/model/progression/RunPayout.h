#pragma once

#include <cstddef>

#include "core/GameSession.h"
#include "model/player/PlayerSlots.h"

namespace game::model
{
/** The coins of one finished run, split between the seats: each guest's own, and the rest for the owner (seat 0). */
struct RunPayout
{
	int Coins[MaxPlayerSlots]{};

	/**
	 * A guest keeps what they earned; those still seated at the end also share the completion bonus (InCompletionCoins,
	 * already part of the team total). The owner gets everything else, the remainder of the split included.
	 */
	static RunPayout Split(const GameSession& InSession, const int InCompletionCoins, const bool (&InSeated)[MaxPlayerSlots])
	{
		int Sharers{ 1 };
		for (std::size_t Seat = 1; Seat < MaxPlayerSlots; ++Seat)
		{
			Sharers += InSeated[Seat] ? 1 : 0;
		}
		RunPayout Result;
		Result.Coins[0] = InSession.Coins;
		for (std::size_t Seat = 1; Seat < MaxPlayerSlots; ++Seat)
		{
			Result.Coins[Seat] = InSession.Seats[Seat].Coins + (InSeated[Seat] ? InCompletionCoins / Sharers : 0);
			Result.Coins[0] -= Result.Coins[Seat];
		}
		return Result;
	}
};
} // namespace game::model
