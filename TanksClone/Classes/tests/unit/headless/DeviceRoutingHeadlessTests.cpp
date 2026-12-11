#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/DeviceRoutingHeadlessTests.h"

#include "model/input/DeviceRegistry.h"

namespace game::tests
{
namespace
{
	model::HubDevice Pad(const model::InputBackend InBackend, const long long InNative, const char* InIdentity = "", const bool bInVirtual = false, const int InVendor = 0)
	{
		model::HubDevice Result;
		Result.Key = { InBackend, InNative };
		Result.Identity = InIdentity;
		Result.bVirtual = bInVirtual;
		Result.VendorId = InVendor;
		Result.ProductId = InVendor ? 1 : 0;
		return Result;
	}
}

void AddDeviceRoutingHeadlessTests(TestSuite& InSuite)
{
	using namespace model;

	InSuite.Add("Devices: backends that reuse a native number get different ids", [](TestContext& InContext)
		{
			DeviceRegistry Registry;
			const DeviceId Sdl = Registry.Connect(Pad(InputBackend::Sdl, 1, "guid-a"));
			const DeviceId Xinput = Registry.Connect(Pad(InputBackend::Xinput, 1));
			InContext.Expect(Sdl != Xinput, "SDL 1 and XInput 1 are two pads");
			InContext.Expect(Sdl >= FirstPadDevice && Xinput >= FirstPadDevice, "pad ids sit after the keyboard ids");
			InContext.ExpectEqual(Registry.Resolve({ InputBackend::Sdl, 1 }), Sdl, "resolve SDL");
			InContext.ExpectEqual(Registry.Resolve({ InputBackend::Xinput, 1 }), Xinput, "resolve XInput"); });

	InSuite.Add("Devices: the same pad seen by two backends has one id; the higher backend is active", [](TestContext& InContext)
		{
			DeviceRegistry Registry;
			int Connected = 0;
			Registry.SetHandlers([&Connected](DeviceId, const HubDevice&)
				{ ++Connected; }, nullptr);
			const DeviceId Real = Registry.Connect(Pad(InputBackend::Sdl, 7, "guid-a"));
			const DeviceId Again = Registry.Connect(Pad(InputBackend::Steam, 99, "guid-a"));
			InContext.ExpectEqual(Again, Real, "same identity, same id");
			InContext.ExpectEqual(Connected, 1, "one connect event");
			InContext.ExpectEqual(Registry.Resolve({ InputBackend::Steam, 99 }), Real, "steam is active");
			InContext.ExpectEqual(Registry.Resolve({ InputBackend::Sdl, 7 }), 0, "sdl is parked: its events are ignored");
			Registry.Disconnect({ InputBackend::Steam, 99 });
			InContext.ExpectEqual(Registry.Resolve({ InputBackend::Sdl, 7 }), Real, "sdl takes over, same id");
			InContext.ExpectEqual(Registry.GetDeviceCount(), std::size_t(1), "no disconnect while a report remains"); });

	InSuite.Add("Devices: a virtual pad with the model of a real one is the same pad", [](TestContext& InContext)
		{
			DeviceRegistry Registry;
			const DeviceId Real = Registry.Connect(Pad(InputBackend::Sdl, 1, "", false, 0x045e));
			const DeviceId Emulated = Registry.Connect(Pad(InputBackend::Xinput, 0, "", true, 0x045e));
			InContext.ExpectEqual(Emulated, Real, "virtual twin joins the real pad");
			const DeviceId Other = Registry.Connect(Pad(InputBackend::Xinput, 1, "", false, 0x045e));
			InContext.Expect(Other != Real, "two real pads of one model stay two"); });

	InSuite.Add("Devices: the last report leaving disconnects the device; ids are not reused", [](TestContext& InContext)
		{
			DeviceRegistry Registry;
			DeviceId Gone = 0;
			Registry.SetHandlers(nullptr, [&Gone](const DeviceId InId)
				{ Gone = InId; });
			const DeviceId First = Registry.Connect(Pad(InputBackend::Sdl, 1, "guid-a"));
			Registry.Disconnect({ InputBackend::Sdl, 1 });
			InContext.ExpectEqual(Gone, First, "disconnect event carries the id");
			InContext.ExpectEqual(Registry.Resolve({ InputBackend::Sdl, 1 }), 0, "unknown now");
			const DeviceId Second = Registry.Connect(Pad(InputBackend::Sdl, 1, "guid-a"));
			InContext.Expect(Second != First, "a replugged pad gets a new id (the slot map restores its slot by identity)"); });

	InSuite.Add("Slots: devices claim free slots in order; a returning pad gets its slot back", [](TestContext& InContext)
		{
			PlayerSlotMap Map;
			InContext.ExpectEqual(Map.Claim(KeyboardWasdDevice, ""), 0, "first claim is slot 0");
			InContext.ExpectEqual(Map.Claim(KeyboardWasdDevice, ""), 0, "claiming again keeps the slot");
			InContext.ExpectEqual(Map.Claim(10, "guid-a"), 1, "pad takes slot 1");
			InContext.ExpectEqual(Map.Claim(KeyboardArrowsDevice, ""), 2, "arrows take slot 2");
			Map.Suspend(10);
			InContext.Expect(Map.IsSuspended(1), "slot waits for its pad");
			InContext.ExpectEqual(Map.SlotOf(10), -1, "a suspended device routes nowhere");
			InContext.ExpectEqual(Map.Claim(11, "guid-b"), 3, "another pad takes the next free slot, not the reserved one");
			InContext.ExpectEqual(Map.Claim(12, "guid-c"), -1, "all four slots are taken");
			InContext.ExpectEqual(Map.Claim(20, "guid-a"), 1, "the pad returns by identity (new device id) and gets slot 1");
			InContext.Expect(!Map.IsSuspended(1), "slot resumes");
			InContext.ExpectEqual(Map.DeviceOf(1), 20, "slot 1 is driven by the new id"); });

	InSuite.Add("Slots: release frees a slot for others; max slots limits claims", [](TestContext& InContext)
		{
			PlayerSlotMap Map;
			Map.SetMaxSlots(2);
			Map.Claim(5, "a");
			Map.Claim(6, "b");
			InContext.ExpectEqual(Map.Claim(7, "c"), -1, "two slots only");
			Map.Release(5);
			InContext.ExpectEqual(Map.Claim(7, "c"), 0, "released slot is free again");
			InContext.ExpectEqual(Map.DeviceOf(5), 0, "no device past the limit"); });
}
} // namespace game::tests
