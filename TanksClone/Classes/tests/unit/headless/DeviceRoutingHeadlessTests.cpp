#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/DeviceRoutingHeadlessTests.h"

#include "model/input/DeviceRegistry.h"
#include "model/input/InputRouter.h"

namespace game::tests
{
namespace
{
	model::HubDevice Pad(const model::InputBackend InBackend, const long long InNative, const char* InIdentity = "", const bool bInVirtual = false, const int InVendor = 0)
	{
		model::HubDevice Result;
		Result.Key = { InBackend, InNative };
		Result.Identity = FPersistentString(InIdentity);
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
			InContext.ExpectEqual(Map.Claim(KeyboardWasdDevice, FPersistentString("")), 0, "first claim is slot 0");
			InContext.ExpectEqual(Map.Claim(KeyboardWasdDevice, FPersistentString("")), 0, "claiming again keeps the slot");
			InContext.ExpectEqual(Map.Claim(10, FPersistentString("guid-a")), 1, "pad takes slot 1");
			InContext.ExpectEqual(Map.Claim(KeyboardArrowsDevice, FPersistentString("")), 2, "arrows take slot 2");
			Map.Suspend(10);
			InContext.Expect(Map.IsSuspended(1), "slot waits for its pad");
			InContext.ExpectEqual(Map.SlotOf(10), -1, "a suspended device routes nowhere");
			InContext.ExpectEqual(Map.Claim(11, FPersistentString("guid-b")), 3, "another pad takes the next free slot, not the reserved one");
			InContext.ExpectEqual(Map.Claim(12, FPersistentString("guid-c")), -1, "all four slots are taken");
			InContext.ExpectEqual(Map.Claim(20, FPersistentString("guid-a")), 1, "the pad returns by identity (new device id) and gets slot 1");
			InContext.Expect(!Map.IsSuspended(1), "slot resumes");
			InContext.ExpectEqual(Map.DeviceOf(1), 20, "slot 1 is driven by the new id"); });

	InSuite.Add("Slots: release frees a slot for others; max slots limits claims", [](TestContext& InContext)
		{
			PlayerSlotMap Map;
			Map.SetMaxSlots(2);
			Map.Claim(5, FPersistentString("a"));
			Map.Claim(6, FPersistentString("b"));
			InContext.ExpectEqual(Map.Claim(7, FPersistentString("c")), -1, "two slots only");
			Map.Release(5);
			InContext.ExpectEqual(Map.Claim(7, FPersistentString("c")), 0, "released slot is free again");
			InContext.ExpectEqual(Map.DeviceOf(5), 0, "no device past the limit"); });

	InSuite.Add("Router: one player sends every button to slot 0", [](TestContext& InContext)
		{
			InputRouter Router;
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::W), true, true), 0, "wasd");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Up), true, true), 0, "arrows");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 2), true, true), 0, "pad 2"); });

	InSuite.Add("Router: fixed devices split the keyboard in two and pads by number", [](TestContext& InContext)
		{
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromKey(Key::W)), KeyboardWasdDevice, "w");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromKey(Key::Space)), KeyboardWasdDevice, "space");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromKey(Key::Left)), KeyboardArrowsDevice, "left");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromKey(Key::Enter)), KeyboardArrowsDevice, "enter");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromPad(PadButton::A, 1)), FirstPadDevice, "pad 1");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromPad(PadButton::A, 3)), FirstPadDevice + 2, "pad 3"); });

	InSuite.Add("Router: with several players a device claims a slot on its first gameplay press; menus use slot 0", [](TestContext& InContext)
		{
			InputRouter Router;
			Router.SetPlayerCount(3);
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Up), true, true), 0, "arrows claim slot 0 first");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Down), true, true), 0, "same device, same slot");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::W), true, true), 1, "wasd is the second device");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 1), true, true), 2, "pad is the third");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 2), true, true), -1, "no fourth slot: ignored");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 2), false, true), 0, "a menu takes any device as slot 0"); });

	InSuite.Add("Router: a key no action joins with does not claim a slot", [](TestContext& InContext)
		{
			InputRouter Router;
			Router.SetPlayerCount(2);
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::H), true, false), 0, "an unbound or non-joining key goes to slot 0");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::W), true, true), 0, "the first joining press still gets slot 0");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Up), true, false), 0, "arrows pressing Esc-like keys claim nothing");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Up), true, true), 1, "so the arrows player can still join with slot 1"); });

	InSuite.Add("Router: a lost pad suspends its slot and the same pad returns to it", [](TestContext& InContext)
		{
			InputRouter Router;
			Router.SetPlayerCount(2);
			const DeviceId First = FirstPadDevice;
			Router.OnDeviceChanged({ First, true, FPersistentString("guid-a") });
			const InputButton PadA = InputButton::FromPad(PadButton::A, PadNumberOfDevice(First));
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::W), true, true), 0, "wasd is player 1");
			InContext.ExpectEqual(Router.RoutePress(PadA, true, true), 1, "the pad is player 2");
			Router.OnDeviceChanged({ First, false, FPersistentString() });
			const DeviceId Again = FirstPadDevice + 1;
			Router.OnDeviceChanged({ Again, true, FPersistentString("guid-a") });
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, PadNumberOfDevice(Again)), true, true), 1, "the replugged pad (new id, same identity) gets slot 1 back");
			Router.OnDeviceChanged({ Again, false, FPersistentString() });
			Router.OnDeviceChanged({ FirstPadDevice + 2, true, FPersistentString("guid-b") });
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 3), true, true), -1, "another pad cannot take the slot that waits for the first one"); });

	InSuite.Add("Devices: a keyboard half reported twice stays one device with its fixed id", [](TestContext& InContext)
		{
			DeviceRegistry Registry;
			HubDevice Keys;
			Keys.Kind = DeviceKind::KeyboardWasd;
			Keys.Key = { InputBackend::Keyboard, 0 };
			HubDevice Other = Keys;
			Other.Key = { InputBackend::Sdl, 5 };
			InContext.ExpectEqual(Registry.Connect(Keys), KeyboardWasdDevice, "fixed id");
			InContext.ExpectEqual(Registry.Connect(Other), KeyboardWasdDevice, "a second report joins it");
			InContext.ExpectEqual(Registry.GetDeviceCount(), std::size_t(1), "one device");
			Registry.Disconnect(Keys.Key);
			InContext.ExpectEqual(Registry.GetDeviceCount(), std::size_t(1), "still there while one report remains");
			InContext.ExpectEqual(DeviceOfPadNumber(PadNumberOfDevice(FirstPadDevice + 4)), FirstPadDevice + 4, "pad number and device id convert both ways"); });
}
} // namespace game::tests
