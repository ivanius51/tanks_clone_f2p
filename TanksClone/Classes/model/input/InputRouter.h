#pragma once

#include "model/input/DeviceRegistry.h"
#include "model/input/InputTypes.h"

namespace game::model
{
/**
 * Decides which player slot a pressed button belongs to. The devices are fixed for now: the keyboard is split into
 * two halves (arrows, Enter and Ctrl are one device, every other key the WASD device) and a pad is the device of its
 * pad number. With one player (the default) and outside gameplay every button goes to slot 0; with several players
 * a device claims the first free slot with its first gameplay press.
 */
class InputRouter
{
public:
	static DeviceId DeviceOf(const InputButton& InButton);

	void SetPlayerCount(std::size_t InCount);
	std::size_t GetPlayerCount() const;
	/** The slot of a button press, -1 when no slot is free for its device. */
	int RoutePress(const InputButton& InButton, bool bInGameplay);

private:
	PlayerSlotMap Slots;
	std::size_t PlayerCount = 1;
};
} // namespace game::model
