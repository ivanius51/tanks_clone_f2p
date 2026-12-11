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

int InputRouter::RoutePress(const InputButton& InButton, const bool bInGameplay)
{
	if (PlayerCount == 1 || !bInGameplay)
	{
		return 0;
	}
	return Slots.Claim(DeviceOf(InButton), std::string());
}
} // namespace game::model
