#pragma once

#include <string>
#include <utility>

#include "model/render/TankColors.h"
#include "templates/TContainers.h"

namespace game::model
{
/** What one seat's profile gives its tank at the start: bought upgrades, unrepaired damage and colours. A replay keeps it. */
struct SeatLoadout
{
	TArray<std::pair<std::string, int>> Upgrades;
	int DamageSteps{ 0 };
	TankSlotColors Colors;
};
} // namespace game::model
