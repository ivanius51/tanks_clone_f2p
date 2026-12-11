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
	/** A pad came or went: a lost pad's slot waits for it, and the same pad (by identity) gets its slot back. */
	void OnDeviceChanged(const DeviceChange& InChange);
	/**
	 * The slot of a button press, -1 when no slot is free for its device. Only a joining press (bInJoins: movement or
	 * fire) claims a slot; any other button of a device without one goes to slot 0 and claims nothing.
	 */
	int RoutePress(const InputButton& InButton, bool bInGameplay, bool bInJoins);

private:
	FPersistentString IdentityOf(DeviceId InDevice) const;

	struct KnownDevice
	{
		DeviceId Id = 0;
		FPersistentString Identity;
	};

	PlayerSlotMap Slots;
	TArray<KnownDevice> Known;
	std::size_t PlayerCount = 1;
};
} // namespace game::model
