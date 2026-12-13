#pragma once

#include <cstdint>

#include "core/ObjectEnumsFwd.h"

namespace game
{
/** Who dealt a hit: the team, the player's seat, and whether it was the tank of a player who left (its kills pay no coins). */
struct DamageSource
{
	ETeam Team;
	bool bAbandoned{ false };
	/** -1 for everybody who is not a seated player: enemies, the AI ally, a left tank. */
	std::int8_t Seat{ -1 };

	DamageSource(const ETeam InTeam, const bool bInAbandoned = false, const std::int8_t InSeat = -1)
		: Team(InTeam)
		, bAbandoned(bInAbandoned)
		, Seat(InSeat)
	{
	}

	bool operator==(const ETeam InTeam) const { return Team == InTeam; }
	bool operator!=(const ETeam InTeam) const { return Team != InTeam; }
};
} // namespace game
