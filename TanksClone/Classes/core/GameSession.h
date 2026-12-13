#pragma once

#include <string>

#include "model/player/PlayerSlots.h"

namespace game::model
{
/** One player's part of the team totals. */
struct SeatTotals
{
	int Score{ 0 };
	int Kills{ 0 };
	int Coins{ 0 };
};

/** What has happened during the current run of a level. */
struct GameSession
{
	int Score{ 0 };
	int Kills{ 0 };
	int Defeated{ 0 };
	int Coins{ 0 };
	int Drops{ 0 };
	int DropsPicked{ 0 };
	int TotalEnemies{ 0 };
	int WaveNumber{ 0 };
	int WaveCount{ 0 };
	std::string LevelName;
	/** By seat; what nobody seated earned (the AI ally) is in the team totals only. */
	SeatTotals Seats[MaxPlayerSlots];
};
} // namespace game::model