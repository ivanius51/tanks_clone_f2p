#pragma once

#include "ports/IGamepadHub.h"

#ifdef TANKS_SDL_INPUT

#include <cstdint>

#include "templates/TContainers.h"

namespace game::platform::sdl
{
/**
 * IGamepadHub over the SDL gamecontroller API (joystick and gamecontroller subsystems only, no SDL window or video,
 * so it sits next to the engine's GLFW window). The left stick acts as the d-pad and the triggers as buttons, like the
 * XInput adapter it replaces; what they mean is up to configs/input/input.json.
 */
class SdlGamepadHub final : public ports::IGamepadHub
{
public:
	SdlGamepadHub();
	~SdlGamepadHub() override;
	SdlGamepadHub(const SdlGamepadHub&) = delete;
	SdlGamepadHub& operator=(const SdlGamepadHub&) = delete;

	void SetHandlers(const DeviceHandler& InDevices, const PadHandler& InButtons) override;
	void Pump() override;

private:
	struct Pad
	{
		int InstanceId{ 0 };
		void* Controller{ nullptr };
		unsigned int Held = 0;
	};

	void OnAdded(int InIndex);
	void OnRemoved(int InInstanceId);
	void Send(Pad& InPad, unsigned int InNow);

	TArray<Pad> Pads;
	DeviceHandler OnDevice;
	PadHandler OnPad;
	bool bReady{ false };
};
} // namespace game::platform::sdl

#endif
