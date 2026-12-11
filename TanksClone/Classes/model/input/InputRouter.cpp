#include "model/input/InputRouter.h"

namespace game::model
{
DeviceId InputRouter::DeviceOf(const InputButton& InButton)
{
	if (InButton.Device == InputDevice::Gamepad)
	{
		return FirstPadDevice + (InButton.Player > 1 ? InButton.Player - 1 : 0);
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

void InputRouter::SetPlayerCount(const std::size_t InCount)
{
	PlayerCount = InCount < 1 ? 1 : (InCount > MaxPlayerSlots ? MaxPlayerSlots : InCount);
	Slots.SetMaxSlots(PlayerCount);
}

std::size_t InputRouter::GetPlayerCount() const
{
	return PlayerCount;
}

std::string InputRouter::IdentityOf(const DeviceId InDevice) const
{
	for (const KnownDevice& Entry : Known)
	{
		if (Entry.Id == InDevice)
		{
			return Entry.Identity;
		}
	}
	return std::string();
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

int InputRouter::RoutePress(const InputButton& InButton, const bool bInGameplay, const bool bInJoins)
{
	if (PlayerCount == 1 || !bInGameplay)
	{
		return 0;
	}
	const DeviceId Device = DeviceOf(InButton);
	const int Existing = Slots.SlotOf(Device);
	if (Existing >= 0)
	{
		return Existing;
	}
	return bInJoins ? Slots.Claim(Device, IdentityOf(Device)) : 0;
}
} // namespace game::model
