#pragma once

#include <cstdint>

#include "core/ObjectEnums.h"

namespace game::model
{
/**
 * Says which objects an overlap trigger (a pickup, a mine, a trap) reacts to: a set of object types and a set of teams.
 * An empty set means "any".
 */
class OverlapFilter
{
public:
	OverlapFilter& AllowType(const EObjectType InType)
	{
		TypeMask |= Bit(static_cast<int>(InType));
		return *this;
	}

	OverlapFilter& AllowTeam(const ETeam InTeam)
	{
		TeamMask |= Bit(static_cast<int>(InTeam));
		return *this;
	}

	bool Accepts(const EObjectType InType, const ETeam InTeam) const
	{
		return (TypeMask == 0U || (TypeMask & Bit(static_cast<int>(InType))) != 0U)
			   && (TeamMask == 0U || (TeamMask & Bit(static_cast<int>(InTeam))) != 0U);
	}

private:
	static constexpr std::uint32_t Bit(const int InIndex) { return 1U << InIndex; }

	std::uint32_t TypeMask{ 0U };
	std::uint32_t TeamMask{ 0U };
};
} // namespace game::model
