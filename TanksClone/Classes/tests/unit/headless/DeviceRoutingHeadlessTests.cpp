#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/DeviceRoutingHeadlessTests.h"

#include "model/input/DeviceRegistry.h"
#include "model/input/PromptIcons.h"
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
			const DeviceId Sdl{ Registry.Connect(Pad(InputBackend::Sdl, 1, "guid-a")) };
			const DeviceId Xinput{ Registry.Connect(Pad(InputBackend::Xinput, 1)) };
			InContext.Expect(Sdl != Xinput, "SDL 1 and XInput 1 are two pads");
			InContext.Expect(Sdl >= FirstPadDevice && Xinput >= FirstPadDevice, "pad ids sit after the keyboard ids");
			InContext.ExpectEqual(Registry.Resolve({ InputBackend::Sdl, 1 }), Sdl, "resolve SDL");
			InContext.ExpectEqual(Registry.Resolve({ InputBackend::Xinput, 1 }), Xinput, "resolve XInput"); });

	InSuite.Add("Devices: the same pad seen by two backends has one id; the higher backend is active", [](TestContext& InContext)
		{
			DeviceRegistry Registry;
			int Connected{ 0 };
			Registry.SetHandlers([&Connected](DeviceId, const HubDevice&)
				{ ++Connected; }, nullptr);
			const DeviceId Real{ Registry.Connect(Pad(InputBackend::Sdl, 7, "guid-a")) };
			const DeviceId Again{ Registry.Connect(Pad(InputBackend::Steam, 99, "guid-a")) };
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
			const DeviceId Real{ Registry.Connect(Pad(InputBackend::Sdl, 1, "", false, 0x045e)) };
			const DeviceId Emulated{ Registry.Connect(Pad(InputBackend::Xinput, 0, "", true, 0x045e)) };
			InContext.ExpectEqual(Emulated, Real, "virtual twin joins the real pad");
			const DeviceId Other{ Registry.Connect(Pad(InputBackend::Xinput, 1, "", false, 0x045e)) };
			InContext.Expect(Other != Real, "two real pads of one model stay two"); });

	InSuite.Add("Devices: the last report leaving disconnects the device; ids are not reused", [](TestContext& InContext)
		{
			DeviceRegistry Registry;
			DeviceId Gone{ 0 };
			Registry.SetHandlers(nullptr, [&Gone](const DeviceId InId)
				{ Gone = InId; });
			const DeviceId First{ Registry.Connect(Pad(InputBackend::Sdl, 1, "guid-a")) };
			Registry.Disconnect({ InputBackend::Sdl, 1 });
			InContext.ExpectEqual(Gone, First, "disconnect event carries the id");
			InContext.ExpectEqual(Registry.Resolve({ InputBackend::Sdl, 1 }), 0, "unknown now");
			const DeviceId Second{ Registry.Connect(Pad(InputBackend::Sdl, 1, "guid-a")) };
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

	InSuite.Add("Slots: release frees a slot for others; a resume needs the identity", [](TestContext& InContext)
		{
			PlayerSlotMap Map;
			for (int Device = 5; Device < 9; ++Device)
			{
				Map.Claim(Device, FPersistentString("pad"));
			}
			InContext.ExpectEqual(Map.Claim(9, FPersistentString("e")), -1, "four slots only");
			Map.Release(6);
			InContext.ExpectEqual(Map.Claim(9, FPersistentString("e")), 1, "a released slot is free again");
			InContext.ExpectEqual(Map.DeviceOf(7), 0, "no device past the last slot");
			InContext.ExpectEqual(Map.TryResume(10, FPersistentString("e")), -1, "nothing is suspended, nothing to resume"); });

	InSuite.Add("Router: a free pad's Start in a menu asks to join; confirming gives it the second seat", [](TestContext& InContext)
		{
			InputRouter Router;
			DeviceId Offered{ 0 };
			Router.RoutePress(InputButton::FromKey(Key::Down), false);
			Router.RoutePress(InputButton::FromPad(PadButton::A, 2), false);
			InContext.Expect(!Router.TakeMenuOffer(Offered), "only Start asks");
			Router.RoutePress(InputButton::FromKey(Key::Down), false);
			Router.RoutePress(InputButton::FromPad(PadButton::Start, 2), false);
			InContext.Expect(Router.TakeMenuOffer(Offered), "the pad asks");
			InContext.ExpectEqual(Offered, DeviceOfPadNumber(2), "that pad");
			InContext.Expect(!Router.TakeMenuOffer(Offered), "the question is taken once");
			InContext.Expect(Router.ConfirmJoin(Offered), "confirmed");
			InContext.Expect(Router.GetMode() == PlayMode::Local, "two players");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::W), true), 0, "either half can be the main player");
			InContext.ExpectEqual(Router.GetDeviceOfSlot(0), KeyboardWasdDevice, "the first press in the level picks it"); });

	InSuite.Add("Router: the pad the main player is using does not ask to join itself", [](TestContext& InContext)
		{
			InputRouter Router;
			DeviceId Offered{ 0 };
			Router.RoutePress(InputButton::FromPad(PadButton::A, 1), false);
			Router.RoutePress(InputButton::FromPad(PadButton::Start, 1), false);
			InContext.Expect(!Router.TakeMenuOffer(Offered), "no offer"); });

	InSuite.Add("Router: Solo sends every device to slot 0, in menus and in gameplay", [](TestContext& InContext)
		{
			InputRouter Router;
			InContext.Expect(Router.GetMode() == PlayMode::Solo, "Solo by default");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::W), true), 0, "wasd");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Up), true), 0, "arrows");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 2), true), 0, "pad 2");
			InContext.ExpectEqual(Router.GetPlayerCount(), std::size_t(1), "one player"); });

	InSuite.Add("Router: fixed devices split the keyboard in two and pads by number", [](TestContext& InContext)
		{
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromKey(Key::W)), KeyboardWasdDevice, "w");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromKey(Key::Space)), KeyboardWasdDevice, "space");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromKey(Key::Left)), KeyboardArrowsDevice, "left");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromKey(Key::Enter)), KeyboardArrowsDevice, "enter");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromPad(PadButton::A, 1)), FirstPadDevice, "pad 1");
			InContext.ExpectEqual(InputRouter::DeviceOf(InputButton::FromPad(PadButton::A, 3)), FirstPadDevice + 2, "pad 3"); });

	InSuite.Add("Router: joining takes the next unbound device and makes the mode Local; the join press is consumed", [](TestContext& InContext)
		{
			InputRouter Router;
			TArray<SlotChange> Changes;
			Router.SetSlotSink([&Changes](const SlotChange& InChange)
				{ Changes.PushBack(InChange); });
			Router.RoutePress(InputButton::FromKey(Key::W), false);
			Router.StartJoin();
			InContext.Expect(Router.IsJoining(), "listening");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Up), false), InputRouter::ConsumedPress, "the joining press is consumed");
			InContext.Expect(!Router.IsJoining(), "listening ends");
			InContext.Expect(Router.GetMode() == PlayMode::Local, "Local");
			InContext.ExpectEqual(Changes.Size(), std::size_t(1), "one slot change");
			InContext.Expect(Changes.Size() == 1 && Changes[0].Event == SlotEvent::Joined && Changes[0].Slot == 1 && Changes[0].Device == KeyboardArrowsDevice, "arrows took slot 1");
			InContext.ExpectEqual(Router.GetDeviceOfSlot(0), KeyboardWasdDevice, "slot 0 stays with the device that pressed last before");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::W), true), 0, "wasd drives slot 0");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Down), true), 1, "arrows drive slot 1");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 1), true), -1, "a device that is not bound is ignored in Local gameplay");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::W), false), 0, "the main player still controls menus");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Down), false), InputRouter::IgnoredPress,
				"a bound secondary player's input is ignored in menus");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 1), false), 0, "an unbound device can still offer to join from a menu"); });

	InSuite.Add("Router: listening has no timeout and only the main device's Escape or B, or CancelJoin, ends it", [](TestContext& InContext)
		{
			InputRouter Router;
			Router.RoutePress(InputButton::FromKey(Key::W), false);
			Router.StartJoin();
			for (int Press = 0; Press < 100; ++Press)
			{
				InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::S), false), 0, "the main device's other presses pass on to the menu");
			}
			InContext.Expect(Router.IsJoining(), "still listening after many presses, nothing times out");
			Router.RoutePress(InputButton::FromKey(Key::Escape), false);
			InContext.Expect(!Router.IsJoining(), "Escape of the main device cancels");
			Router.StartJoin();
			Router.CancelJoin();
			InContext.Expect(!Router.IsJoining(), "CancelJoin (mouse, touch) cancels");
			Router.ToggleJoin();
			InContext.Expect(Router.IsJoining(), "the co-op button listens");
			Router.ToggleJoin();
			InContext.Expect(!Router.IsJoining(), "and cancels when pressed again");
			InContext.Expect(Router.GetMode() == PlayMode::Solo, "Solo all along"); });

	InSuite.Add("Router: a pad's B cancels only for the main pad; the joining device's own Escape or B joins", [](TestContext& InContext)
		{
			InputRouter Router;
			Router.RoutePress(InputButton::FromPad(PadButton::A, 1), false);
			Router.StartJoin();
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Escape), false), InputRouter::ConsumedPress, "an unbound keyboard pressing Escape joins");
			InContext.Expect(!Router.IsJoining() && Router.GetMode() == PlayMode::Local, "it joined, it did not cancel");
			Router.StartJoin();
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Escape), false), InputRouter::IgnoredPress, "a secondary player's press (even Escape) is ignored while listening");
			InContext.Expect(Router.IsJoining(), "and does not end it");
			Router.RoutePress(InputButton::FromPad(PadButton::B, 1), false);
			InContext.Expect(!Router.IsJoining(), "B of the main pad cancels");
			InContext.ExpectEqual(Router.GetPlayerCount(), std::size_t(2), "nobody changed"); });

	InSuite.Add("Router: during play an unbound pad's Start joins; the main pad's Start does not", [](TestContext& InContext)
		{
			InputRouter Router;
			TArray<SlotChange> Changes;
			Router.SetSlotSink([&Changes](const SlotChange& InChange)
				{ Changes.PushBack(InChange); });
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::Start, 1), true), 0, "the very first press is the main player's (it pauses, nobody joins)");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::Start, 1), true), 0, "the main pad's Start still pauses");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 3), true), 0, "a pad that plays in Solo drives player 1, so it is a main device now");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::Start, 3), true), 0, "and its Start does not join");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::Start, 2), true), InputRouter::ConsumedPress, "a pad nobody used before joins at once with Start");
			InContext.Expect(Router.GetMode() == PlayMode::Local && Router.GetPlayerCount() == 2, "Local with two players");
			InContext.Expect(Changes.Size() == 1 && Changes[0].Event == SlotEvent::Joined && Changes[0].Slot == 1, "slot 1 joined");
			InContext.ExpectEqual(Router.GetDeviceOfSlot(0), FirstPadDevice + 2, "slot 0 went to the main device used last (pad 3)");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::Start, 2), true), 1, "now bound, its Start is its own"); });

	InSuite.Add("Router: during play the free keyboard half joins by holding Enter or Tab, a tap does not", [](TestContext& InContext)
		{
			InputButton Held;
			InputRouter Router;
			Router.RoutePress(InputButton::FromKey(Key::W), true);
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Tab), true), 0, "Tab is the main player's own key (WASD set)");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Enter), true), 0, "Enter is played as usual");
			InContext.Expect(!Router.Tick(0.5f, Held), "not held long enough");
			Router.RouteRelease(InputButton::FromKey(Key::Enter));
			InContext.Expect(!Router.Tick(1.0f, Held) && Router.GetMode() == PlayMode::Solo, "a tap joins nobody");
			Router.RoutePress(InputButton::FromKey(Key::Enter), true);
			InContext.Expect(Router.Tick(InputRouter::KeyboardJoinHold, Held) && Router.GetMode() == PlayMode::Local, "held: joined");
			InContext.ExpectEqual(Router.GetDeviceOfSlot(1), KeyboardArrowsDevice, "as the arrows");
			InContext.ExpectEqual(Router.GetDeviceOfSlot(0), KeyboardWasdDevice, "the main player keeps WASD");
			InputRouter Moving;
			Moving.RoutePress(InputButton::FromKey(Key::W), true);
			Moving.RoutePress(InputButton::FromKey(Key::Enter), true);
			Moving.RoutePress(InputButton::FromKey(Key::Up), true);
			InContext.Expect(Moving.Tick(1.0f, Held), "moving while holding the join key still joins");
			InputRouter Other;
			Other.RoutePress(InputButton::FromKey(Key::Up), true);
			Other.RoutePress(InputButton::FromKey(Key::Tab), true);
			InContext.Expect(Other.Tick(1.0f, Held), "with an arrows main player, Tab (WASD set) joins");
			InputRouter Both;
			Both.RoutePress(InputButton::FromKey(Key::W), true);
			Both.RoutePress(InputButton::FromKey(Key::Up), true);
			Both.RoutePress(InputButton::FromKey(Key::Enter), true);
			InContext.Expect(!Both.Tick(2.0f, Held), "a main player who used both halves joins nobody"); });

	InSuite.Add("Router: a spare pad is one that is connected and nobody plays with", [](TestContext& InContext)
		{
			InputRouter Router;
			InContext.Expect(!Router.HasSparePad(), "no pads");
			Router.OnDeviceChanged(DeviceChange{ FirstPadDevice, true, FPersistentString("pad-a") });
			InContext.Expect(Router.HasSparePad(), "connected, unused");
			Router.RoutePress(InputButton::FromPad(PadButton::A, 1), true);
			InContext.Expect(!Router.HasSparePad(), "the main player's pad is not spare"); });

	InSuite.Add("Router: join during play can be switched off; the menu button still works", [](TestContext& InContext)
		{
			InputRouter Router;
			InContext.Expect(Router.IsJoinDuringPlay(), "on by default");
			Router.SetJoinDuringPlay(false);
			Router.RoutePress(InputButton::FromKey(Key::W), true);
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::Start, 1), true), 0, "a stray pad's Start joins nobody");
			InContext.Expect(Router.GetMode() == PlayMode::Solo, "Solo");
			Router.StartJoin();
			Router.RoutePress(InputButton::FromPad(PadButton::A, 2), false);
			InContext.Expect(Router.GetMode() == PlayMode::Local, "listening from the pause menu still joins"); });

	InSuite.Add("Prompt icons: buttons map to Kenney frames per pad family, unknown ones to nothing", [](TestContext& InContext)
		{
			InContext.Expect(GetPromptFrame(InputButton::FromKey(Key::Enter), PadFamily::Xbox) == "keyboard_enter", "enter");
			InContext.Expect(GetPromptFrame(InputButton::FromKey(Key::W), PadFamily::Xbox) == "keyboard_w", "letter");
			InContext.Expect(GetPromptFrame(InputButton::FromKey(Key::Up), PadFamily::Switch) == "keyboard_arrow_up", "arrow");
			InContext.Expect(GetPromptFrame(InputButton::FromKey(Key::Other), PadFamily::Xbox).empty(), "unknown key: text fallback");
			InContext.Expect(GetPromptFrame(InputButton::FromPad(PadButton::A, 1), PadFamily::Xbox) == "xbox_button_a", "xbox A");
			InContext.Expect(GetPromptFrame(InputButton::FromPad(PadButton::A, 1), PadFamily::PlayStation) == "playstation_button_cross", "playstation A is a cross");
			InContext.Expect(GetPromptFrame(InputButton::FromPad(PadButton::RightTrigger, 1), PadFamily::Switch) == "switch_button_zr", "switch trigger");
			InContext.Expect(GetPromptFrame(InputButton::FromPad(PadButton::DPadLeft, 1), PadFamily::SteamDeck) == "steamdeck_dpad_left", "d-pad");
			InContext.Expect(GetPromptFrame(InputButton::FromPad(PadButton::A, 1), PadFamily::Generic).empty(), "generic pad: text fallback"); });

	InSuite.Add("Prompt icons: the pad family follows the name the backend reports", [](TestContext& InContext)
		{
			InContext.Expect(PadFamilyFromName("Xbox Wireless Controller") == PadFamily::Xbox, "xbox");
			InContext.Expect(PadFamilyFromName("8BitDo Ultimate 2C Wireless Controller") == PadFamily::Xbox, "an unknown brand named controller keeps the xbox layout");
			InContext.Expect(PadFamilyFromName("Wireless Controller") == PadFamily::PlayStation, "SDL's name of a DualShock 4");
			InContext.Expect(PadFamilyFromName("PS5 Controller") == PadFamily::PlayStation, "ps5");
			InContext.Expect(PadFamilyFromName("Nintendo Switch Pro Controller") == PadFamily::Switch, "switch");
			InContext.Expect(PadFamilyFromName("Steam Deck") == PadFamily::SteamDeck, "steam deck"); });

	InSuite.Add("Router: PLAYERS 2 opens the level listening; the first device that presses is the main player", [](TestContext& InContext)
		{
			InputRouter Router;
			Router.OnLevelStart();
			InContext.Expect(!Router.IsJoining(), "one player: not listening");
			Router.SetPlayersAtStart(2);
			InContext.ExpectEqual(Router.GetPlayersAtStart(), std::size_t(2), "stored");
			Router.OnLevelStart();
			InContext.Expect(Router.IsJoining(), "two players: listening from the first frame");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Up), false), 0, "the first press (arrows) is the main player's, not a join");
			InContext.ExpectEqual(Router.GetDeviceOfSlot(0), KeyboardArrowsDevice, "slot 0 is the arrows");
			InContext.Expect(Router.IsJoining() && Router.GetMode() == PlayMode::Solo, "still listening, still Solo");
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 2), false), InputRouter::ConsumedPress, "the next unbound device joins");
			InContext.Expect(Router.GetMode() == PlayMode::Local, "Local");
			Router.OnLevelStart();
			InContext.Expect(!Router.IsJoining(), "a restart in Local keeps the devices and does not listen again");
			InContext.ExpectEqual(Router.GetPlayerCount(), std::size_t(2), "both players stay"); });

	InSuite.Add("Router: with a keyboard main player Escape cancels from either half, and the other half joins by movement keys only", [](TestContext& InContext)
		{
			InputRouter Arrows;
			Arrows.RoutePress(InputButton::FromKey(Key::Up), true);
			Arrows.StartJoin();
			InContext.ExpectEqual(Arrows.RoutePress(InputButton::FromKey(Key::Escape), false), InputRouter::ConsumedPress, "Escape belongs to the WASD half but the arrows player cancels with it");
			InContext.Expect(!Arrows.IsJoining() && Arrows.GetMode() == PlayMode::Solo, "cancelled, nobody joined");
			InputRouter Wasd;
			Wasd.RoutePress(InputButton::FromKey(Key::W), true);
			Wasd.StartJoin();
			InContext.ExpectEqual(Wasd.RoutePress(InputButton::FromKey(Key::Enter), false), 0, "Enter is a shared menu key: the main player confirms, nobody joins");
			InContext.Expect(Wasd.IsJoining(), "still listening");
			InContext.ExpectEqual(Wasd.RoutePress(InputButton::FromKey(Key::Left), false), InputRouter::ConsumedPress, "an arrow key joins");
			InContext.ExpectEqual(Wasd.GetDeviceOfSlot(1), KeyboardArrowsDevice, "as the arrows"); });

	InSuite.Add("Router: a fifth device does not join and its press is not consumed; leaving forgets a device as a main device", [](TestContext& InContext)
		{
			InputRouter Router;
			Router.RoutePress(InputButton::FromKey(Key::W), true);
			for (int Pad = 1; Pad <= 3; ++Pad)
			{
				Router.StartJoin();
				Router.RoutePress(InputButton::FromPad(PadButton::A, Pad), false);
			}
			Router.StartJoin();
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 4), false), InputRouter::IgnoredPress, "no free slot: ignored, not consumed");
			Router.Unbind(3);
			Router.RoutePress(InputButton::FromPad(PadButton::A, 3), true);
			Router.SetSolo();
			InputRouter Fresh;
			Fresh.RoutePress(InputButton::FromKey(Key::W), true);
			Fresh.StartJoin();
			Fresh.RoutePress(InputButton::FromPad(PadButton::A, 1), false);
			Fresh.Unbind(1);
			InContext.ExpectEqual(Fresh.RoutePress(InputButton::FromPad(PadButton::Start, 1), true), InputRouter::ConsumedPress, "the device that left can join again with Start (it was not a main device)"); });

	InSuite.Add("Router: joining stops without a free slot; SetSolo frees all secondary slots", [](TestContext& InContext)
		{
			InputRouter Router;
			Router.RoutePress(InputButton::FromKey(Key::W), false);
			for (int Pad = 1; Pad <= 3; ++Pad)
			{
				Router.StartJoin();
				Router.RoutePress(InputButton::FromPad(PadButton::A, Pad), false);
			}
			InContext.ExpectEqual(Router.GetPlayerCount(), std::size_t(4), "four players");
			Router.StartJoin();
			Router.RoutePress(InputButton::FromPad(PadButton::A, 4), false);
			InContext.ExpectEqual(Router.GetPlayerCount(), std::size_t(4), "a fifth device does not fit");
			InContext.Expect(!Router.IsJoining(), "and listening ends");
			Router.SetSolo();
			InContext.Expect(Router.GetMode() == PlayMode::Solo, "Solo");
			InContext.ExpectEqual(Router.GetPlayerCount(), std::size_t(1), "one player");
			InContext.ExpectEqual(Router.GetDeviceOfSlot(2), 0, "secondary slots are free"); });

	InSuite.Add("Router: a lost pad suspends its slot and the same pad returns to it", [](TestContext& InContext)
		{
			InputRouter Router;
			const DeviceId First{ FirstPadDevice };
			Router.OnDeviceChanged({ First, true, FPersistentString("guid-a") });
			Router.RoutePress(InputButton::FromKey(Key::W), false);
			Router.StartJoin();
			Router.RoutePress(InputButton::FromPad(PadButton::A, PadNumberOfDevice(First)), false);
			InContext.ExpectEqual(Router.GetDeviceOfSlot(1), First, "the pad is player 2");
			Router.OnDeviceChanged({ First, false, FPersistentString() });
			InContext.ExpectEqual(Router.GetDeviceOfSlot(1), 0, "its slot waits");
			const DeviceId Again{ FirstPadDevice + 1 };
			Router.OnDeviceChanged({ Again, true, FPersistentString("guid-a") });
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, PadNumberOfDevice(Again)), true), 1, "the replugged pad (new id, same identity) gets slot 1 back");
			Router.OnDeviceChanged({ Again, false, FPersistentString() });
			Router.OnDeviceChanged({ FirstPadDevice + 2, true, FPersistentString("guid-b") });
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromPad(PadButton::A, 3), true), -1, "another pad cannot take the slot that waits for the first one"); });

	InSuite.Add("Router: a lost pad reports Suspended, resume reports Resumed, and a suspended slot can still be unbound", [](TestContext& InContext)
		{
			InputRouter Router;
			TArray<SlotChange> Changes;
			Router.SetSlotSink([&Changes](const SlotChange& InChange)
				{ Changes.PushBack(InChange); });
			Router.OnDeviceChanged({ FirstPadDevice, true, FPersistentString("guid-a") });
			Router.RoutePress(InputButton::FromKey(Key::W), false);
			Router.StartJoin();
			Router.RoutePress(InputButton::FromPad(PadButton::A, 1), false);
			Router.OnDeviceChanged({ FirstPadDevice, false, FPersistentString() });
			InContext.Expect(Changes.Size() == 2 && Changes[1].Event == SlotEvent::Suspended && Changes[1].Slot == 1, "Suspended for slot 1");
			InContext.ExpectEqual(Router.GetPlayerCount(), std::size_t(2), "the suspended slot still counts");
			Router.OnDeviceChanged({ FirstPadDevice + 1, true, FPersistentString("guid-a") });
			Router.RoutePress(InputButton::FromPad(PadButton::A, 2), true);
			InContext.Expect(Changes.Size() == 3 && Changes[2].Event == SlotEvent::Resumed, "Resumed");
			Router.OnDeviceChanged({ FirstPadDevice + 1, false, FPersistentString() });
			Router.Unbind(1);
			InContext.Expect(Router.GetMode() == PlayMode::Solo, "unbinding a suspended slot works and returns to Solo");
			InContext.ExpectEqual(Router.GetPlayerCount(), std::size_t(1), "one player"); });

	InSuite.Add("Router: a lost main pad hands the main slot to the device that joins", [](TestContext& InContext)
		{
			InputRouter Router;
			Router.OnDeviceChanged({ FirstPadDevice, true, FPersistentString("guid-a") });
			Router.RoutePress(InputButton::FromPad(PadButton::A, 1), false);
			Router.StartJoin();
			Router.RoutePress(InputButton::FromKey(Key::Up), false);
			Router.OnDeviceChanged({ FirstPadDevice, false, FPersistentString() });
			Router.RoutePress(InputButton::FromKey(Key::W), false);
			Router.StartJoin();
			InContext.ExpectEqual(Router.GetDeviceOfSlot(0), KeyboardWasdDevice, "slot 0 moved to the device that pressed last");
			Router.RoutePress(InputButton::FromKey(Key::S), false);
			InContext.ExpectEqual(Router.RoutePress(InputButton::FromKey(Key::Escape), false), InputRouter::ConsumedPress, "its Escape cancels");
			InContext.Expect(!Router.IsJoining(), "listening ends"); });

	InSuite.Add("Devices: a keyboard half reported twice stays one device with its fixed id", [](TestContext& InContext)
		{
			DeviceRegistry Registry;
			HubDevice Keys;
			Keys.Kind = DeviceKind::KeyboardWasd;
			Keys.Key = { InputBackend::Keyboard, 0 };
			HubDevice Other{ Keys };
			Other.Key = { InputBackend::Sdl, 5 };
			InContext.ExpectEqual(Registry.Connect(Keys), KeyboardWasdDevice, "fixed id");
			InContext.ExpectEqual(Registry.Connect(Other), KeyboardWasdDevice, "a second report joins it");
			InContext.ExpectEqual(Registry.GetDeviceCount(), std::size_t(1), "one device");
			Registry.Disconnect(Keys.Key);
			InContext.ExpectEqual(Registry.GetDeviceCount(), std::size_t(1), "still there while one report remains");
			InContext.ExpectEqual(DeviceOfPadNumber(PadNumberOfDevice(FirstPadDevice + 4)), FirstPadDevice + 4, "pad number and device id convert both ways"); });
}
} // namespace game::tests
