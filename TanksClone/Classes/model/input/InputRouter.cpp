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
	std::size_t Count{ 0 };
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
	StartJoinListening(false);
}

void InputRouter::StartJoinListening(const bool bInDeferMain)
{
	if (Slots.IsSuspended(0))
	{
		// The main pad was lost: the device that is playing now takes the main slot.
		Slots.ReleaseSlot(0);
	}
	bMainPending = false;
	if (!Slots.IsTaken(0))
	{
		if (bInDeferMain && MainDevice == 0)
		{
			bMainPending = true;
		}
		else
		{
			const DeviceId Main{ MainDeviceForJoin() };
			Slots.Claim(Main, IdentityOf(Main));
		}
	}
	bJoining = true;
}

void InputRouter::CancelJoin()
{
	bJoining = false;
	bMainPending = false;
}

bool InputRouter::IsKeyboardDevice(const DeviceId InDevice)
{
	return InDevice == KeyboardWasdDevice || InDevice == KeyboardArrowsDevice;
}

bool InputRouter::IsSecondaryDevice(const DeviceId InDevice) const
{
	return Slots.SlotOf(InDevice) > 0;
}

void InputRouter::ToggleJoin()
{
	if (bJoining)
	{
		CancelJoin();
	}
	else
	{
		StartJoin();
	}
}

void InputRouter::SetJoinDuringPlay(const bool bInEnabled)
{
	bJoinDuringPlay = bInEnabled;
}

bool InputRouter::IsJoinDuringPlay() const
{
	return bJoinDuringPlay;
}

void InputRouter::SetPlayersAtStart(const std::size_t InCount)
{
	PlayersAtStart = InCount < 1 ? 1 : (InCount > MaxPlayerSlots ? MaxPlayerSlots : InCount);
}

std::size_t InputRouter::GetPlayersAtStart() const
{
	return PlayersAtStart;
}

void InputRouter::OnLevelStart()
{
	if (PlayersAtStart > 1 && Mode == PlayMode::Solo)
	{
		StartJoinListening(true);
	}
}

DeviceId InputRouter::MainDeviceForJoin() const
{
	return MainDevice != 0 ? MainDevice : LastDevice;
}

bool InputRouter::IsMainUsed(const DeviceId InDevice) const
{
	for (const DeviceId Used : MainUsed)
	{
		if (Used == InDevice)
		{
			return true;
		}
	}
	return false;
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
	const DeviceId Device{ Slots.BoundDeviceOf(InSlot) };
	Slots.ReleaseSlot(InSlot);
	for (std::size_t Index = 0; Index < MainUsed.Size(); ++Index)
	{
		if (MainUsed[Index] == Device)
		{
			MainUsed.RemoveAt(Index);
			break;
		}
	}
	Emit(InSlot, Device, SlotEvent::Left);
}

void InputRouter::Unbind(const std::size_t InSlot)
{
	if (InSlot == 0)
	{
		return;
	}
	Free(InSlot);
	bool bAnySecondary{ false };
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
	Gone.PushBack(InChange.Id);
	const int LostSlot{ Slots.SlotOf(InChange.Id) };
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

bool InputRouter::Join(const DeviceId InDevice)
{
	const int Slot{ Slots.Claim(InDevice, IdentityOf(InDevice)) };
	if (Slot <= 0)
	{
		return false;
	}
	Mode = PlayMode::Local;
	Emit(static_cast<std::size_t>(Slot), InDevice, SlotEvent::Joined);
	return true;
}

int InputRouter::RouteJoinPress(const DeviceId InDevice, const InputButton& InButton)
{
	if (bMainPending)
	{
		// Nobody has played yet: the first device that presses is the main player's, listening goes on.
		bMainPending = false;
		Slots.Claim(InDevice, IdentityOf(InDevice));
		return 0;
	}
	const DeviceId MainBound{ Slots.BoundDeviceOf(0) };
	const bool bKeyboardButton{ InButton.Device == InputDevice::Keyboard };
	if (bKeyboardButton && IsKeyboardDevice(MainBound))
	{
		// One physical keyboard: Escape of either half is the main player's cancel; the other half joins with its movement keys only.
		if (InButton.Code == static_cast<int>(Key::Escape))
		{
			CancelJoin();
			return ConsumedPress;
		}
		if (InDevice == MainBound)
		{
			return 0;
		}
		if (IsSecondaryDevice(InDevice))
		{
			return IgnoredPress;
		}
		const Key Code{ static_cast<Key>(InButton.Code) };
		const bool bMovement{ Code == Key::Up || Code == Key::Down || Code == Key::Left || Code == Key::Right
							  || Code == Key::W || Code == Key::A || Code == Key::S || Code == Key::D };
		if (!bMovement)
		{
			return 0;
		}
		CancelJoin();
		return Join(InDevice) ? ConsumedPress : IgnoredPress;
	}
	const int Bound{ Slots.SlotOf(InDevice) };
	if (Bound == 0)
	{
		if (InButton.Device == InputDevice::Gamepad && InButton.Code == static_cast<int>(PadButton::B))
		{
			CancelJoin();
			return ConsumedPress;
		}
		return 0;
	}
	if (Bound > 0)
	{
		return IgnoredPress;
	}
	// Any press of a device that is not bound joins, so the joining device's own Escape or B cannot cancel its join.
	CancelJoin();
	return Join(InDevice) ? ConsumedPress : IgnoredPress;
}

bool InputRouter::CanJoinDuringPlay(const DeviceId InDevice, const InputButton& InButton) const
{
	if (!bJoinDuringPlay || MainUsed.IsEmpty() || Slots.SlotOf(InDevice) >= 0 || IsMainUsed(InDevice))
	{
		return false;
	}
	if (InButton.Device == InputDevice::Gamepad)
	{
		return InButton.Code == static_cast<int>(PadButton::Start);
	}
	return InButton.Code == static_cast<int>(InDevice == KeyboardArrowsDevice ? Key::Enter : Key::Tab);
}

bool InputRouter::TryJoinDuringPlay(const DeviceId InDevice)
{
	if (!Slots.IsTaken(0))
	{
		const DeviceId Main{ MainDeviceForJoin() };
		if (Slots.Claim(Main, IdentityOf(Main)) != 0)
		{
			return false;
		}
	}
	return Join(InDevice);
}

void InputRouter::RouteRelease(const InputButton& InButton)
{
	if (HeldDevice != 0 && InButton == HeldButton)
	{
		HeldDevice = 0;
	}
}

bool InputRouter::Tick(const float InDelta, InputButton& OutButton)
{
	if (HeldDevice == 0)
	{
		return false;
	}
	HeldTime += InDelta;
	if (HeldTime < KeyboardJoinHold)
	{
		return false;
	}
	const DeviceId Device{ HeldDevice };
	HeldDevice = 0;
	if (bJoining || !CanJoinDuringPlay(Device, HeldButton) || !TryJoinDuringPlay(Device))
	{
		return false;
	}
	OutButton = HeldButton;
	return true;
}

bool InputRouter::TakeMenuOffer(DeviceId& OutDevice)
{
	if (OfferDevice == 0)
	{
		return false;
	}
	OutDevice = OfferDevice;
	OfferDevice = 0;
	return true;
}

bool InputRouter::ConfirmJoin(const DeviceId InDevice)
{
	if (Slots.SlotOf(InDevice) >= 0)
	{
		return false;
	}
	for (const DeviceId Lost : Gone)
	{
		if (Lost == InDevice)
		{
			return false;
		}
	}
	if (!Slots.IsTaken(0))
	{
		const DeviceId Main{ MainDevice != 0 ? MainDevice : OfferMain };
		if (Main == InDevice || Slots.Claim(Main, IdentityOf(Main)) != 0)
		{
			return false;
		}
	}
	if (!Join(InDevice))
	{
		return false;
	}
	ReleaseMainSeat();
	return true;
}

void InputRouter::ReleaseMainSeat()
{
	Slots.ReleaseSlot(0);
	MainDevice = 0;
	MainUsed.Clear();
}


bool InputRouter::HasSparePad() const
{
	for (const KnownDevice& Entry : Known)
	{
		if (Entry.Id >= FirstPadDevice && Slots.SlotOf(Entry.Id) < 0 && !IsMainUsed(Entry.Id))
		{
			return true;
		}
	}
	return false;
}

int InputRouter::RoutePress(const InputButton& InButton, const bool bInGameplay)
{
	const DeviceId Device{ DeviceOf(InButton) };
	const DeviceId Previous{ LastDevice };
	LastDevice = Device;
	if (bJoining)
	{
		return RouteJoinPress(Device, InButton);
	}
	if (bInGameplay)
	{
		bool bHolding{ false };
		if (CanJoinDuringPlay(Device, InButton))
		{
			if (InButton.Device == InputDevice::Gamepad)
			{
				return TryJoinDuringPlay(Device) ? ConsumedPress : IgnoredPress;
			}
			// The press itself is played as usual; the join happens if the key stays down.
			HeldDevice = Device;
			HeldButton = InButton;
			HeldTime = 0.0f;
			bHolding = true;
		}
		// Seated from the menu: whoever plays first and is nobody else's is the main player.
		if (Mode == PlayMode::Local && !Slots.IsTaken(0) && Slots.SlotOf(Device) < 0)
		{
			Slots.Claim(Device, IdentityOf(Device));
		}
		// The half holding its join key is not the main player's, whatever else it presses meanwhile.
		if (!bHolding && Device != HeldDevice && (Mode == PlayMode::Solo || Slots.SlotOf(Device) == 0))
		{
			MainDevice = Device;
			if (!IsMainUsed(Device))
			{
				MainUsed.PushBack(Device);
			}
		}
	}
	if (!bInGameplay && InButton.Device == InputDevice::Gamepad && InButton.Code == static_cast<int>(PadButton::Start)
		&& Slots.SlotOf(Device) < 0 && !IsMainUsed(Device) && Previous != Device)
	{
		OfferDevice = Device;
		OfferMain = Previous;
	}
	if (!bInGameplay && Mode == PlayMode::Local && IsSecondaryDevice(Device))
	{
		return IgnoredPress;
	}
	if (Mode == PlayMode::Solo || !bInGameplay)
	{
		return 0;
	}
	const int Existing{ Slots.SlotOf(Device) };
	if (Existing >= 0)
	{
		return Existing;
	}
	const int Resumed{ Slots.TryResume(Device, IdentityOf(Device)) };
	if (Resumed >= 0)
	{
		Emit(static_cast<std::size_t>(Resumed), Device, SlotEvent::Resumed);
		return Resumed;
	}
	return IgnoredPress;
}
} // namespace game::model
