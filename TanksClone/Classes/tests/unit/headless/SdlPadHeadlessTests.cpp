#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/SdlPadHeadlessTests.h"

#ifdef TANKS_SDL_INPUT

#include "SDL.h"

#include "model/input/DeviceRegistry.h"
#include "model/input/InputRouter.h"
#include "platform/sdl/SdlGamepadHub.h"
#include "templates/TContainers.h"

namespace game::tests
{
namespace
{
	using model::PadButton;

	/** An SDL virtual pad that looks like an Xbox 360 pad, so the built-in mapping applies; no hardware needed. */
	class VirtualPad
	{
	public:
		VirtualPad()
		{
			SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
			SDL_VirtualJoystickDesc Desc;
			SDL_zero(Desc);
			Desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
			Desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
			Desc.naxes = SDL_CONTROLLER_AXIS_MAX;
			Desc.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
			Desc.name = "Test virtual pad";
			Desc.vendor_id = 0x045e;
			Desc.product_id = 0x028e;
			Index = SDL_JoystickAttachVirtualEx(&Desc);
		}

		~VirtualPad()
		{
			if (Index >= 0)
			{
				SDL_JoystickDetachVirtual(Index);
			}
			SDL_QuitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
		}

		bool IsValid() const { return Index >= 0; }

		SDL_Joystick* Open()
		{
			if (!Stick)
			{
				Stick = SDL_JoystickOpen(Index);
			}
			return Stick;
		}

		void Close()
		{
			if (Stick)
			{
				SDL_JoystickClose(Stick);
				Stick = nullptr;
			}
		}

		void Detach()
		{
			Close();
			SDL_JoystickDetachVirtual(Index);
			Index = -1;
		}

	private:
		int Index{ -1 };
		SDL_Joystick* Stick{ nullptr };
	};

	struct Recorder
	{
		TArray<ports::IGamepadHub::DeviceEvent> Devices;
		TArray<ports::IGamepadHub::PadEvent> Pads;

		void Attach(platform::sdl::SdlGamepadHub& InHub)
		{
			InHub.SetHandlers([this](const ports::IGamepadHub::DeviceEvent& InEvent)
				{ Devices.PushBack(InEvent); },
				[this](const ports::IGamepadHub::PadEvent& InEvent)
				{ Pads.PushBack(InEvent); });
		}

		/** The connect events of the test's virtual pads: a real pad plugged into the machine is reported too and must not matter. */
		TArray<model::HubDevice> Virtuals() const
		{
			TArray<model::HubDevice> Result;
			for (const ports::IGamepadHub::DeviceEvent& Event : Devices)
			{
				if (Event.bConnected && Event.Device.bVirtual)
				{
					Result.PushBack(Event.Device);
				}
			}
			return Result;
		}

		bool Disconnected(const model::DeviceKey& InKey) const
		{
			for (const ports::IGamepadHub::DeviceEvent& Event : Devices)
			{
				if (!Event.bConnected && Event.Device.Key == InKey)
				{
					return true;
				}
			}
			return false;
		}

		bool Saw(const model::DeviceKey& InKey, const PadButton InButton, const bool bInPressed) const
		{
			for (const ports::IGamepadHub::PadEvent& Event : Pads)
			{
				if (Event.Key == InKey && Event.Button == InButton && Event.bPressed == bInPressed)
				{
					return true;
				}
			}
			return false;
		}
	};
}

void AddSdlPadHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("SDL pad: a virtual pad connects, its buttons, stick and trigger arrive, and it disconnects", [](TestContext& InContext)
		{
			platform::sdl::SdlGamepadHub Hub;
			Recorder Seen;
			Seen.Attach(Hub);
			VirtualPad Pad;
			InContext.Expect(Pad.IsValid(), "the virtual pad attaches");
			Hub.Pump();
			const TArray<model::HubDevice> Virtuals{ Seen.Virtuals() };
			InContext.ExpectEqual(Virtuals.Size(), std::size_t(1), "one connect event for the virtual pad");
			if (Virtuals.IsEmpty())
			{
				return;
			}
			const model::DeviceKey Key{ Virtuals[0].Key };
			InContext.Expect(Key.Backend == model::InputBackend::Sdl, "from the SDL backend");
			InContext.Expect(!Virtuals[0].Name.IsEmpty(), "has a name");

			SDL_Joystick* const Stick = Pad.Open();
			InContext.Expect(Stick != nullptr, "the test can drive the pad");
			SDL_JoystickSetVirtualButton(Stick, SDL_CONTROLLER_BUTTON_A, 1);
			Hub.Pump();
			InContext.Expect(Seen.Saw(Key, PadButton::A, true), "button A down");
			SDL_JoystickSetVirtualButton(Stick, SDL_CONTROLLER_BUTTON_A, 0);
			Hub.Pump();
			InContext.Expect(Seen.Saw(Key, PadButton::A, false), "button A up");

			SDL_JoystickSetVirtualAxis(Stick, SDL_CONTROLLER_AXIS_LEFTY, -30000);
			Hub.Pump();
			InContext.Expect(Seen.Saw(Key, PadButton::DPadUp, true), "the stick up presses d-pad up");
			SDL_JoystickSetVirtualAxis(Stick, SDL_CONTROLLER_AXIS_LEFTY, 0);
			SDL_JoystickSetVirtualAxis(Stick, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 30000);
			Hub.Pump();
			InContext.Expect(Seen.Saw(Key, PadButton::DPadUp, false), "stick back to centre releases d-pad up");
			InContext.Expect(Seen.Saw(Key, PadButton::RightTrigger, true), "the trigger is a button");

			SDL_JoystickSetVirtualButton(Stick, SDL_CONTROLLER_BUTTON_START, 1);
			Hub.Pump();
			Pad.Detach();
			Hub.Pump();
			InContext.Expect(Seen.Saw(Key, PadButton::Start, false), "a held button is released when the pad goes away");
			InContext.Expect(Seen.Saw(Key, PadButton::RightTrigger, false), "so is the trigger");
			InContext.Expect(Seen.Disconnected(Key), "and a disconnect event follows"); });

	InSuite.Add("SDL pad: through the registry and the router a pad reaches its slot; two pads get two slots", [](TestContext& InContext)
		{
			platform::sdl::SdlGamepadHub Hub;
			Recorder Seen;
			Seen.Attach(Hub);
			VirtualPad First;
			VirtualPad Second;
			Hub.Pump();
			const TArray<model::HubDevice> Virtuals{ Seen.Virtuals() };
			InContext.ExpectEqual(Virtuals.Size(), std::size_t(2), "two virtual pads connect");
			if (Virtuals.Size() != 2)
			{
				return;
			}
			model::DeviceRegistry Registry;
			const model::DeviceId IdA{ Registry.Connect(Virtuals[0]) };
			const model::DeviceId IdB{ Registry.Connect(Virtuals[1]) };
			InContext.Expect(IdA != IdB && IdA >= model::FirstPadDevice, "two pads of one backend are two devices, never merged");
			model::InputRouter Router;
			Router.RoutePress(model::InputButton::FromKey(model::Key::W), false);
			Router.StartJoin();
			Router.RoutePress(model::InputButton::FromPad(PadButton::A, model::PadNumberOfDevice(IdA)), false);
			InContext.ExpectEqual(Router.GetDeviceOfSlot(1), IdA, "the first virtual pad joins as player 2");
			Router.StartJoin();
			Router.RoutePress(model::InputButton::FromPad(PadButton::A, model::PadNumberOfDevice(IdB)), false);
			InContext.ExpectEqual(Router.GetDeviceOfSlot(2), IdB, "the second one as player 3"); });
}
} // namespace game::tests

#else

namespace game::tests
{
void AddSdlPadHeadlessTests(TestSuite&)
{
}
} // namespace game::tests

#endif
