#pragma once

#include <cstddef>

#include "game/control/PlayerControls.h"
#include "services/InputManager.h"

namespace game
{
/** Sends a player slot's gameplay actions, received from the InputManager, to that slot's tank as commands. */
class PlayerInputController
{
public:
	/** The default slot 0 is the main player, whose tank is named PLAYER. */
	explicit PlayerInputController(std::size_t InSlot = 0);
	~PlayerInputController();
	PlayerInputController(const PlayerInputController&) = delete;
	PlayerInputController& operator=(const PlayerInputController&) = delete;

	void SetLocked(bool bInLocked) { Controls.SetLocked(bInLocked); }
	bool IsLocked() const { return Controls.IsLocked(); }
	std::size_t GetSlot() const { return Slot; }

private:
	std::size_t Slot{ 0 };
	PlayerControls Controls;
	InputManager::ListenerId Listener{ 0 };
};
} // namespace game
