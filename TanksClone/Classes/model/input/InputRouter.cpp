#include "model/input/InputRouter.h"

namespace game::model
{
DeviceId InputRouter::DeviceOf(const InputButton& InButton)
{
	if (InButton.Device == InputDevice::Gamepad)
	{
		return DeviceOfPadNumber(InButton.Player);
	}
	switch (static_cast<Key>(InButton.Code))
	{
	case Key::Up:
	case Key::Down:
	case Key::Left:
	case Key::Right:
	case Key::Enter:
	case Key::Ctrl:
		return KeyboardArrowsDevice;
	default:
		return KeyboardWasdDevice;
	}
}

void InputRouter::SetSlotSink(const SlotSink& InSink)
{
	Sink = InSink;
}

PlayMode InputRouter::GetMode() const
{
	return Mode;
}

bool InputRouter::IsJoining() const
{
	return bJoining;
}

std::size_t InputRouter::GetPlayerCount() const
{
	std::size_t Count = 0;
	for (std::size_t Slot = 0; Slot < MaxPlayerSlots; ++Slot)
	{
		Count += Slots.IsTaken(Slot) ? 1 : 0;
	}
	return Mode == PlayMode::Solo ? 1 : Count;
}

DeviceId InputRouter::GetDeviceOfSlot(const std::size_t InSlot) const
{
	return Slots.DeviceOf(InSlot);
}

void InputRouter::StartJoin()
{
	if (Slots.IsSuspended(0))
	{
		// The main pad was lost: the device that is playing now takes the main slot.
		Slots.ReleaseSlot(0);
	}
	if (!Slots.IsTaken(0))
	{
		Slots.Claim(LastDevice, IdentityOf(LastDevice));
	}
	bJoining = true;
}

void InputRouter::CancelJoin()
{
	bJoining = false;
}

void InputRouter::Emit(const std::size_t InSlot, const DeviceId InDevice, const SlotEvent InEvent) const
{
	if (Sink)
	{
		Sink(SlotChange{ InSlot, InDevice, InEvent });
	}
}

void InputRouter::Free(const std::size_t InSlot)
{
	if (!Slots.IsTaken(InSlot))
	{
		return;
	}
	const DeviceId Device = Slots.BoundDeviceOf(InSlot);
	Slots.ReleaseSlot(InSlot);
	Emit(InSlot, Device, SlotEvent::Left);
}

void InputRouter::Unbind(const std::size_t InSlot)
{
	if (InSlot == 0)
	{
		return;
	}
	Free(InSlot);
	bool bAnySecondary = false;
	for (std::size_t Slot = 1; Slot < MaxPlayerSlots; ++Slot)
	{
		bAnySecondary = bAnySecondary || Slots.IsTaken(Slot);
	}
	if (!bAnySecondary)
	{
		Mode = PlayMode::Solo;
	}
}

void InputRouter::SetSolo()
{
	bJoining = false;
	for (std::size_t Slot = 1; Slot < MaxPlayerSlots; ++Slot)
	{
		Free(Slot);
	}
	Slots.ReleaseSlot(0);
	Mode = PlayMode::Solo;
}

FPersistentString InputRouter::IdentityOf(const DeviceId InDevice) const
{
	for (const KnownDevice& Entry : Known)
	{
		if (Entry.Id == InDevice)
		{
			return Entry.Identity;
		}
	}
	return FPersistentString();
}

void InputRouter::OnDeviceChanged(const DeviceChange& InChange)
{
	if (InChange.bConnected)
	{
		for (KnownDevice& Entry : Known)
		{
			if (Entry.Id == InChange.Id)
			{
				Entry.Identity = InChange.Identity;
				return;
			}
		}
		Known.PushBack({ InChange.Id, InChange.Identity });
		return;
	}
	const int LostSlot = Slots.SlotOf(InChange.Id);
	Slots.Suspend(InChange.Id);
	if (LostSlot >= 0)
	{
		Emit(static_cast<std::size_t>(LostSlot), InChange.Id, SlotEvent::Suspended);
	}
	for (std::size_t Index = 0; Index < Known.Size(); ++Index)
	{
		if (Known[Index].Id == InChange.Id)
		{
			Known.RemoveAt(Index);
			break;
		}
	}
}

int InputRouter::RouteJoinPress(const DeviceId InDevice)
{
	const int Bound = Slots.SlotOf(InDevice);
	if (Bound == 0)
	{
		bJoining = false;
		return -1;
	}
	if (Bound > 0)
	{
		bJoining = false;
		Unbind(static_cast<std::size_t>(Bound));
		return -1;
	}
	const int Slot = Slots.Claim(InDevice, IdentityOf(InDevice));
	bJoining = false;
	if (Slot > 0)
	{
		Mode = PlayMode::Local;
		Emit(static_cast<std::size_t>(Slot), InDevice, SlotEvent::Joined);
	}
	return -1;
}

int InputRouter::RoutePress(const InputButton& InButton, const bool bInGameplay)
{
	const DeviceId Device = DeviceOf(InButton);
	LastDevice = Device;
	if (bJoining)
	{
		return RouteJoinPress(Device);
	}
	if (Mode == PlayMode::Solo || !bInGameplay)
	{
		return 0;
	}
	const int Existing = Slots.SlotOf(Device);
	if (Existing >= 0)
	{
		return Existing;
	}
	const int Resumed = Slots.TryResume(Device, IdentityOf(Device));
	if (Resumed >= 0)
	{
		Emit(static_cast<std::size_t>(Resumed), Device, SlotEvent::Resumed);
	}
	return Resumed;
}
} // namespace game::model
