#pragma once


#include "model/input/PromptIcons.h"
#include "model/player/PlayerSlots.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TStoredString.h"

namespace game::model
{
/** Session-unique id of a physical input device as the game sees it, never reused until restart. 0 = none. */
using DeviceId = int;

/** The two keyboard halves are fixed virtual devices: one physical keyboard, two key sets. */
constexpr DeviceId KeyboardWasdDevice{ 1 };
constexpr DeviceId KeyboardArrowsDevice{ 2 };
constexpr DeviceId FirstPadDevice{ 3 };

/** The pad number a pad's buttons carry (InputButton::Player, 1-based) for a device id, and back. */
constexpr int PadNumberOfDevice(const DeviceId InDevice)
{
	return InDevice - FirstPadDevice + 1;
}
constexpr DeviceId DeviceOfPadNumber(const int InPadNumber)
{
	return FirstPadDevice + (InPadNumber > 1 ? InPadNumber - 1 : 0);
}

/** Who reports a device. The order is the priority: a later backend wins when two see the same pad. */
enum class InputBackend
{
	Xinput,
	Cocos,
	Sdl,
	GameInput,
	Steam,
	Keyboard
};

enum class DeviceKind
{
	KeyboardWasd,
	KeyboardArrows,
	Gamepad
};

/** What a backend knows: its own number for the device (SDL instance id, XInput slot, ...). Two backends may reuse a number. */
struct DeviceKey
{
	InputBackend Backend{ InputBackend::Sdl };
	long long Native = 0;

	bool operator==(const DeviceKey& InOther) const { return Backend == InOther.Backend && Native == InOther.Native; }
};

/** A device as one backend reports it, before the game gives it an id. */
struct HubDevice
{
	DeviceKey Key;
	DeviceKind Kind{ DeviceKind::Gamepad };
	FPersistentString Name;
	/** A stable hint across plugs and backends (SDL GUID + serial, Steam id); empty when the backend has none. */
	FPersistentString Identity;
	/** An emulated pad (Steam Input, a driver layer) that mirrors a real one. */
	bool bVirtual{ false };
	int VendorId{ 0 };
	int ProductId{ 0 };
};

/** A device came or went, as the input port reports it to the game. The identity is empty for a disconnect. */
struct DeviceChange
{
	DeviceId Id{ 0 };
	bool bConnected{ false };
	FPersistentString Identity;
	PadFamily Family{ PadFamily::Xbox };
};

/**
 * Gives physical devices their ids. Backends run side by side, so their numbers collide and one pad may be reported by
 * several of them: the registry groups those reports into one device id, keeps the highest-priority backend active and
 * parks the others, which take over (same id, no disconnect) when the active one goes away.
 */
class DeviceRegistry
{
public:
	using ConnectedHandler = TFunction<void(DeviceId, const HubDevice&)>;
	using DisconnectedHandler = TFunction<void(DeviceId)>;

	void SetHandlers(const ConnectedHandler& InConnected, const DisconnectedHandler& InDisconnected);

	/** The id of the physical device behind this report (new, or the one a duplicate already has). */
	DeviceId Connect(const HubDevice& InDevice);
	void Disconnect(const DeviceKey& InKey);

	/** The id of an active report; 0 for an unknown or parked one (its events are ignored). */
	DeviceId Resolve(const DeviceKey& InKey) const;
	std::size_t GetDeviceCount() const;

private:
	struct Device
	{
		DeviceId Id{ 0 };
		TArray<HubDevice> Reports;
		std::size_t Active{ 0 };
	};

	static bool IsSamePad(const HubDevice& InA, const HubDevice& InB);
	static std::size_t BestReport(const Device& InDevice);

	TArray<Device> Devices;
	DeviceId NextId{ FirstPadDevice };
	ConnectedHandler OnConnected;
	DisconnectedHandler OnDisconnected;
};

/**
 * Which player slot each device drives. A device claims the first free slot (or the one it held before: a pad that
 * returns by identity gets its slot back). A disconnect only suspends the slot, so the tank can wait for its pad.
 */
class PlayerSlotMap
{
public:
	/** The slot of the device, claiming one when it has none; -1 when all slots are taken. */
	int Claim(DeviceId InDevice, const FPersistentString& InIdentity);
	int SlotOf(DeviceId InDevice) const;
	/** A device with the identity of a suspended slot takes it back (-1 when there is none). */
	int TryResume(DeviceId InDevice, const FPersistentString& InIdentity);
	DeviceId DeviceOf(std::size_t InSlot) const;
	bool IsSuspended(std::size_t InSlot) const;
	/** Taken by a device, also while it is suspended (a lost pad). */
	bool IsTaken(std::size_t InSlot) const;
	/** The device of a taken slot, also while it is suspended; 0 for a free slot. */
	DeviceId BoundDeviceOf(std::size_t InSlot) const;
	void ReleaseSlot(std::size_t InSlot);
	/** The pad went away: its slot waits for it. */
	void Suspend(DeviceId InDevice);
	/** Gives the slot up for good. */
	void Release(DeviceId InDevice);

private:
	struct Slot
	{
		DeviceId Device{ 0 };
		FPersistentString Identity;
		bool bTaken{ false };
		bool bSuspended{ false };
	};

	Slot Slots[MaxPlayerSlots];
};
} // namespace game::model
