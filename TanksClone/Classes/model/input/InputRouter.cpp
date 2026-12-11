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
		Count += Slots.DeviceOf(Slot) != 0 ? 1 : 0;
	}
	return Mode == PlayMode::Solo ? 1 : Count;
}

DeviceId InputRouter::GetDeviceOfSlot(const std::size_t InSlot) const
{
	return Slots.DeviceOf(InSlot);
}

void InputRouter::StartJoin()
{
	if (Slots.DeviceOf(0) == 0)
	{
		Slots.Claim(LastDevice, IdentityOf(LastDevice));
	}
	bJoining = true;
}

void InputRouter::CancelJoin()
{
	bJoining = false;
}

void InputRouter::Free(const std::size_t InSlot)
{
	const DeviceId Device = Slots.DeviceOf(InSlot);
	if (Device == 0)
	{
		return;
	}
	Slots.Release(Device);
	if (Sink)
	{
		Sink(SlotChange{ InSlot, Device, false });
	}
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
		bAnySecondary = bAnySecondary || Slots.DeviceOf(Slot) != 0;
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
	Slots.Release(Slots.DeviceOf(0));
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
		Known.PushBack({ InChange.Id, InChange.Identity });
		return;
	}
	Slots.Suspend(InChange.Id);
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
		if (Sink)
		{
			Sink(SlotChange{ static_cast<std::size_t>(Slot), InDevice, true });
		}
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
	return Existing >= 0 ? Existing : Slots.TryResume(Device, IdentityOf(Device));
}
} // namespace game::model
