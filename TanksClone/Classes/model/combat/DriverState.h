#pragma once

#include <cstdint>

#include "model/component/Component.h"

namespace game::model
{
/**
 * Who is driving one tank and whether it may act: frozen by the level, AI paused, handed on by a player who left, and
 * the player seat it belongs to. Plain flags.
 */
class DriverState final : public IComponent
{
public:
	void SetFrozen(const bool bInFrozen) { bFrozen = bInFrozen; }
	bool IsFrozen() const { return bFrozen; }
	void SetAiSuspended(const bool bInSuspended) { bAiSuspended = bInSuspended; }
	bool IsAiSuspended() const { return bAiSuspended; }
	/** The tank of a player who left earns no coins and is credited to no seat. */
	void SetLeftByPlayer(const bool bInLeft) { bLeftByPlayer = bInLeft; }
	bool IsLeftByPlayer() const { return bLeftByPlayer; }
	/** The player's seat the tank belongs to; -1 for everybody else. */
	void SetSeat(const std::int8_t InSeat) { Seat = InSeat; }
	/** The seat its hits are credited to: none once the player has left. */
	std::int8_t GetCreditedSeat() const { return bLeftByPlayer ? std::int8_t{ -1 } : Seat; }

private:
	bool bFrozen{ false };
	bool bAiSuspended{ false };
	bool bLeftByPlayer{ false };
	std::int8_t Seat{ -1 };
};
} // namespace game::model
