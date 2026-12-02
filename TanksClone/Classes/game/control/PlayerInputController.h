#pragma once

#include "game/control/PlayerControls.h"
#include "services/InputManager.h"

namespace game
{
/** Sends the player's gameplay actions, received from the InputManager, to the player object as commands. */
class PlayerInputController
{
public:
	PlayerInputController();
	~PlayerInputController();
	PlayerInputController(const PlayerInputController&) = delete;
	PlayerInputController& operator=(const PlayerInputController&) = delete;

	void SetLocked(bool bInLocked) { Controls.SetLocked(bInLocked); }
	bool IsLocked() const { return Controls.IsLocked(); }

private:
	PlayerControls Controls;
	InputManager::ListenerId Listener = 0;
};
} // namespace game
