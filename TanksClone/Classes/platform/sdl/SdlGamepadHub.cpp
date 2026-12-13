#include "platform/sdl/SdlGamepadHub.h"

#ifdef TANKS_SDL_INPUT

#include <cstdlib>

#include "SDL.h"

#include "model/base/Log.h"

namespace game::platform::sdl
{
namespace
{
	using model::PadButton;

	// Bits of the packed state: one per PadButton, set while it is down.
	constexpr unsigned int Bit(const PadButton InButton)
	{
		return 1u << static_cast<unsigned int>(InButton);
	}

	int HubCount{ 0 };

	constexpr int StickDeadZone{ 12000 };
	constexpr int TriggerThreshold{ 12000 };

	constexpr std::pair<SDL_GameControllerButton, PadButton> Buttons[] = {
		{ SDL_CONTROLLER_BUTTON_A, PadButton::A },
		{ SDL_CONTROLLER_BUTTON_B, PadButton::B },
		{ SDL_CONTROLLER_BUTTON_X, PadButton::X },
		{ SDL_CONTROLLER_BUTTON_Y, PadButton::Y },
		{ SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PadButton::LeftShoulder },
		{ SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PadButton::RightShoulder },
		{ SDL_CONTROLLER_BUTTON_BACK, PadButton::Back },
		{ SDL_CONTROLLER_BUTTON_START, PadButton::Start },
		{ SDL_CONTROLLER_BUTTON_DPAD_UP, PadButton::DPadUp },
		{ SDL_CONTROLLER_BUTTON_DPAD_DOWN, PadButton::DPadDown },
		{ SDL_CONTROLLER_BUTTON_DPAD_LEFT, PadButton::DPadLeft },
		{ SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PadButton::DPadRight },
	};

	unsigned int Pack(SDL_GameController* const InController)
	{
		unsigned int Result = 0;
		for (const auto& [Source, Button] : Buttons)
		{
			if (SDL_GameControllerGetButton(InController, Source))
			{
				Result |= Bit(Button);
			}
		}
		const int X{ SDL_GameControllerGetAxis(InController, SDL_CONTROLLER_AXIS_LEFTX) };
		const int Y{ SDL_GameControllerGetAxis(InController, SDL_CONTROLLER_AXIS_LEFTY) };
		// The stick picks its stronger axis only, so a diagonal never presses two directions (SDL's Y grows downwards).
		if (std::abs(X) >= std::abs(Y))
		{
			Result |= X > StickDeadZone ? Bit(PadButton::DPadRight) : (X < -StickDeadZone ? Bit(PadButton::DPadLeft) : 0u);
		}
		else
		{
			Result |= Y > StickDeadZone ? Bit(PadButton::DPadDown) : (Y < -StickDeadZone ? Bit(PadButton::DPadUp) : 0u);
		}
		if (SDL_GameControllerGetAxis(InController, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > TriggerThreshold)
		{
			Result |= Bit(PadButton::LeftTrigger);
		}
		if (SDL_GameControllerGetAxis(InController, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > TriggerThreshold)
		{
			Result |= Bit(PadButton::RightTrigger);
		}
		return Result;
	}
}

SdlGamepadHub::SdlGamepadHub()
{
	// SDL has one global event queue: a second hub would take events from the first.
	if (++HubCount > 1)
	{
		model::Log::Info("More than one SdlGamepadHub: they share SDL's event queue and miss each other's devices");
	}
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	bReady = SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) == 0;
	if (!bReady)
	{
		model::Log::Info("SDL gamepads unavailable: %s", SDL_GetError());
	}
}

SdlGamepadHub::~SdlGamepadHub()
{
	--HubCount;
	for (Pad& Entry : Pads)
	{
		SDL_GameControllerClose(static_cast<SDL_GameController*>(Entry.Controller));
	}
	if (bReady)
	{
		SDL_QuitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
	}
}

void SdlGamepadHub::SetHandlers(const DeviceHandler& InDevices, const PadHandler& InButtons)
{
	OnDevice = InDevices;
	OnPad = InButtons;
}

void SdlGamepadHub::OnAdded(const int InIndex)
{
	if (!SDL_IsGameController(InIndex))
	{
		return;
	}
	SDL_GameController* const Controller = SDL_GameControllerOpen(InIndex);
	if (!Controller)
	{
		return;
	}
	SDL_Joystick* const Joystick = SDL_GameControllerGetJoystick(Controller);
	Pad Added;
	Added.InstanceId = static_cast<int>(SDL_JoystickInstanceID(Joystick));
	Added.Controller = Controller;
	Pads.PushBack(Added);

	char Guid[40] = {};
	SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(Joystick), Guid, sizeof(Guid));
	const char* const Serial = SDL_GameControllerGetSerial(Controller);
	ports::IGamepadHub::DeviceEvent Event;
	Event.bConnected = true;
	Event.Device.Key = { model::InputBackend::Sdl, Added.InstanceId };
	Event.Device.Kind = model::DeviceKind::Gamepad;
	const char* const Name = SDL_GameControllerName(Controller);
	Event.Device.Name = FPersistentString(Name ? Name : "");
	Event.Device.Identity = FPersistentString(std::string(Guid) + (Serial ? std::string("/") + Serial : std::string()));
	Event.Device.VendorId = SDL_GameControllerGetVendor(Controller);
	Event.Device.ProductId = SDL_GameControllerGetProduct(Controller);
	Event.Device.bVirtual = SDL_JoystickIsVirtual(InIndex) == SDL_TRUE;
	if (OnDevice)
	{
		OnDevice(Event);
	}
}

void SdlGamepadHub::OnRemoved(const int InInstanceId)
{
	for (std::size_t Index = 0; Index < Pads.Size(); ++Index)
	{
		if (Pads[Index].InstanceId != InInstanceId)
		{
			continue;
		}
		Send(Pads[Index], 0u);
		SDL_GameControllerClose(static_cast<SDL_GameController*>(Pads[Index].Controller));
		Pads.RemoveAt(Index);
		ports::IGamepadHub::DeviceEvent Event;
		Event.bConnected = false;
		Event.Device.Key = { model::InputBackend::Sdl, InInstanceId };
		if (OnDevice)
		{
			OnDevice(Event);
		}
		return;
	}
}

void SdlGamepadHub::Send(Pad& InPad, const unsigned int InNow)
{
	const unsigned int Was = InPad.Held;
	InPad.Held = InNow;
	if (Was == InNow || !OnPad)
	{
		return;
	}
	for (unsigned int Index = 1; Index < static_cast<unsigned int>(PadButton::Count); ++Index)
	{
		const unsigned int Mask = 1u << Index;
		if ((Was & Mask) != (InNow & Mask))
		{
			OnPad(ports::IGamepadHub::PadEvent{ { model::InputBackend::Sdl, InPad.InstanceId }, static_cast<PadButton>(Index), (InNow & Mask) != 0 });
		}
	}
}

void SdlGamepadHub::Pump()
{
	if (!bReady)
	{
		return;
	}
	SDL_Event Event;
	while (SDL_PollEvent(&Event))
	{
		if (Event.type == SDL_CONTROLLERDEVICEADDED)
		{
			OnAdded(Event.cdevice.which);
		}
		else if (Event.type == SDL_CONTROLLERDEVICEREMOVED)
		{
			OnRemoved(Event.cdevice.which);
		}
	}
	for (Pad& Entry : Pads)
	{
		Send(Entry, Pack(static_cast<SDL_GameController*>(Entry.Controller)));
	}
}
} // namespace game::platform::sdl

#endif
