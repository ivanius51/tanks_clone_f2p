#pragma once

#include "model/input/DeviceRegistry.h"
#include "model/input/InputTypes.h"
#include "model/player/PlayMode.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game::model
{
/** A device took a player slot (bJoined) or lost it. Slot 0 is the main player and never changes. */
struct SlotChange
{
	std::size_t Slot = 0;
	DeviceId Device = 0;
	bool bJoined = false;
};

/**
 * Decides which player slot a pressed button belongs to.
 * The devices are fixed for now: the keyboard is split into two halves (arrows, Enter and Ctrl are one device, every
 * other key the WASD device) and a pad is the device of its pad number.
 *
 * Solo (the default): every device drives slot 0. Local: each bound device drives its own slot; a device that is not
 * bound is ignored in gameplay. Joining: StartJoin() makes the router listen, the next press of a device that is not
 * bound takes the next free slot (the mode becomes Local); the press of a bound device instead unbinds it (a secondary
 * slot is freed, and with no secondary slot left the mode is Solo again). Presses are consumed while listening.
 */
class InputRouter
{
public:
	using SlotSink = TFunction<void(const SlotChange&)>;

	static DeviceId DeviceOf(const InputButton& InButton);

	void SetSlotSink(const SlotSink& InSink);
	PlayMode GetMode() const;
	bool IsJoining() const;
	/** How many slots are bound to a device (1 in Solo). */
	std::size_t GetPlayerCount() const;
	DeviceId GetDeviceOfSlot(std::size_t InSlot) const;

	/** Starts listening for another player's device. Slot 0 is bound to the device that pressed last. */
	void StartJoin();
	void CancelJoin();
	/** Frees a secondary slot; with none left the mode goes back to Solo. */
	void Unbind(std::size_t InSlot);
	/** Back to Solo: every secondary slot is freed. */
	void SetSolo();

	/** A pad came or went: a lost pad's slot waits for it, and the same pad (by identity) gets its slot back. */
	void OnDeviceChanged(const DeviceChange& InChange);
	/**
	 * The slot of a button press: the main slot outside gameplay and in Solo, the device's slot in Local gameplay.
	 * -1 means nobody gets the press (a consumed join press, an unbound device in Local, no free slot).
	 */
	int RoutePress(const InputButton& InButton, bool bInGameplay);

private:
	FPersistentString IdentityOf(DeviceId InDevice) const;
	int RouteJoinPress(DeviceId InDevice);
	void Free(std::size_t InSlot);

	struct KnownDevice
	{
		DeviceId Id = 0;
		FPersistentString Identity;
	};

	PlayerSlotMap Slots;
	TArray<KnownDevice> Known;
	SlotSink Sink;
	PlayMode Mode = PlayMode::Solo;
	bool bJoining = false;
	DeviceId LastDevice = KeyboardWasdDevice;
};
} // namespace game::model
