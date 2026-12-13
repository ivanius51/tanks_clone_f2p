#pragma once

#include "core/ObjectEnumsFwd.h"

namespace game
{
/** Who dealt a hit: the team, and whether it was the tank of a player who left (its kills pay no coins). */
struct DamageSource
{
	ETeam Team;
	bool bAbandoned{ false };

	DamageSource(const ETeam InTeam, const bool bInAbandoned = false)
		: Team(InTeam)
		, bAbandoned(bInAbandoned)
	{
	}

	bool operator==(const ETeam InTeam) const { return Team == InTeam; }
	bool operator!=(const ETeam InTeam) const { return Team != InTeam; }
};
} // namespace game
