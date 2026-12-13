#include "model/input/DeviceRegistry.h"

namespace game::model
{
void DeviceRegistry::SetHandlers(const ConnectedHandler& InConnected, const DisconnectedHandler& InDisconnected)
{
	OnConnected = InConnected;
	OnDisconnected = InDisconnected;
}

bool DeviceRegistry::IsSamePad(const HubDevice& InA, const HubDevice& InB)
{
	if (InA.Key.Backend == InB.Key.Backend)
	{
		return false;
	}
	if (!InA.Identity.IsEmpty() && InA.Identity == InB.Identity)
	{
		return true;
	}
	const bool bSameModel{ InA.VendorId != 0 && InA.VendorId == InB.VendorId && InA.ProductId == InB.ProductId };
	return bSameModel && (InA.bVirtual || InB.bVirtual);
}

std::size_t DeviceRegistry::BestReport(const Device& InDevice)
{
	std::size_t Best{ 0 };
	for (std::size_t Index = 1; Index < InDevice.Reports.Size(); ++Index)
	{
		if (InDevice.Reports[Index].Key.Backend > InDevice.Reports[Best].Key.Backend)
		{
			Best = Index;
		}
	}
	return Best;
}

DeviceId DeviceRegistry::Connect(const HubDevice& InDevice)
{
	for (Device& Existing : Devices)
	{
		for (const HubDevice& Report : Existing.Reports)
		{
			if (Report.Key == InDevice.Key)
			{
				return Existing.Id;
			}
		}
	}
	if (InDevice.Kind != DeviceKind::Gamepad)
	{
		const DeviceId Fixed{ InDevice.Kind == DeviceKind::KeyboardWasd ? KeyboardWasdDevice : KeyboardArrowsDevice };
		for (Device& Existing : Devices)
		{
			if (Existing.Id == Fixed)
			{
				Existing.Reports.PushBack(InDevice);
				Existing.Active = BestReport(Existing);
				return Fixed;
			}
		}
		Device Keyboard;
		Keyboard.Id = Fixed;
		Keyboard.Reports.PushBack(InDevice);
		Devices.PushBack(Keyboard);
		if (OnConnected)
		{
			OnConnected(Fixed, InDevice);
		}
		return Fixed;
	}
	for (Device& Existing : Devices)
	{
		if (IsSamePad(Existing.Reports[Existing.Active], InDevice))
		{
			Existing.Reports.PushBack(InDevice);
			Existing.Active = BestReport(Existing);
			return Existing.Id;
		}
	}
	Device Added;
	Added.Id = NextId++;
	Added.Reports.PushBack(InDevice);
	Devices.PushBack(Added);
	if (OnConnected)
	{
		OnConnected(Added.Id, InDevice);
	}
	return Added.Id;
}

void DeviceRegistry::Disconnect(const DeviceKey& InKey)
{
	for (std::size_t DeviceIndex = 0; DeviceIndex < Devices.Size(); ++DeviceIndex)
	{
		Device& Existing{ Devices[DeviceIndex] };
		for (std::size_t Index = 0; Index < Existing.Reports.Size(); ++Index)
		{
			if (!(Existing.Reports[Index].Key == InKey))
			{
				continue;
			}
			Existing.Reports.RemoveAt(Index);
			if (Existing.Reports.IsEmpty())
			{
				const DeviceId Gone{ Existing.Id };
				Devices.RemoveAt(DeviceIndex);
				if (OnDisconnected)
				{
					OnDisconnected(Gone);
				}
			}
			else
			{
				Existing.Active = BestReport(Existing);
			}
			return;
		}
	}
}

DeviceId DeviceRegistry::Resolve(const DeviceKey& InKey) const
{
	for (const Device& Existing : Devices)
	{
		if (Existing.Reports[Existing.Active].Key == InKey)
		{
			return Existing.Id;
		}
	}
	return 0;
}

std::size_t DeviceRegistry::GetDeviceCount() const
{
	return Devices.Size();
}

int PlayerSlotMap::SlotOf(const DeviceId InDevice) const
{
	for (std::size_t Slot = 0; Slot < MaxPlayerSlots; ++Slot)
	{
		if (Slots[Slot].bTaken && !Slots[Slot].bSuspended && Slots[Slot].Device == InDevice)
		{
			return static_cast<int>(Slot);
		}
	}
	return -1;
}

DeviceId PlayerSlotMap::DeviceOf(const std::size_t InSlot) const
{
	return InSlot < MaxPlayerSlots && Slots[InSlot].bTaken && !Slots[InSlot].bSuspended ? Slots[InSlot].Device : 0;
}

bool PlayerSlotMap::IsSuspended(const std::size_t InSlot) const
{
	return InSlot < MaxPlayerSlots && Slots[InSlot].bTaken && Slots[InSlot].bSuspended;
}

bool PlayerSlotMap::IsTaken(const std::size_t InSlot) const
{
	return InSlot < MaxPlayerSlots && Slots[InSlot].bTaken;
}

DeviceId PlayerSlotMap::BoundDeviceOf(const std::size_t InSlot) const
{
	return IsTaken(InSlot) ? Slots[InSlot].Device : 0;
}

void PlayerSlotMap::ReleaseSlot(const std::size_t InSlot)
{
	if (InSlot < MaxPlayerSlots)
	{
		Slots[InSlot] = Slot();
	}
}

int PlayerSlotMap::Claim(const DeviceId InDevice, const FPersistentString& InIdentity)
{
	const int Existing{ SlotOf(InDevice) };
	if (Existing >= 0)
	{
		return Existing;
	}
	const int Resumed{ TryResume(InDevice, InIdentity) };
	if (Resumed >= 0)
	{
		return Resumed;
	}
	for (std::size_t Slot = 0; Slot < MaxPlayerSlots; ++Slot)
	{
		if (!Slots[Slot].bTaken)
		{
			Slots[Slot] = { InDevice, InIdentity, true, false };
			return static_cast<int>(Slot);
		}
	}
	return -1;
}

int PlayerSlotMap::TryResume(const DeviceId InDevice, const FPersistentString& InIdentity)
{
	if (InIdentity.IsEmpty())
	{
		return -1;
	}
	for (std::size_t Slot = 0; Slot < MaxPlayerSlots; ++Slot)
	{
		if (Slots[Slot].bTaken && Slots[Slot].bSuspended && Slots[Slot].Identity == InIdentity)
		{
			Slots[Slot].Device = InDevice;
			Slots[Slot].bSuspended = false;
			return static_cast<int>(Slot);
		}
	}
	return -1;
}

void PlayerSlotMap::Suspend(const DeviceId InDevice)
{
	const int Slot{ SlotOf(InDevice) };
	if (Slot >= 0)
	{
		Slots[Slot].bSuspended = true;
	}
}

void PlayerSlotMap::Release(const DeviceId InDevice)
{
	for (Slot& Entry : Slots)
	{
		if (Entry.bTaken && Entry.Device == InDevice)
		{
			Entry = Slot();
		}
	}
}
} // namespace game::model
