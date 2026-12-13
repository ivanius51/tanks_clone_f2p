#pragma once

#include "model/input/DeviceRegistry.h"
#include "model/input/InputTypes.h"
#include "templates/TFunction.h"

namespace game::ports
{
/**
 * Port: one backend's gamepads (SDL, XInput, Steam Input, ...). It reports devices coming and going and their
 * buttons under the backend's own device key; the DeviceRegistry turns keys into game device ids, so several hubs can
 * run side by side. Pump() is called once per frame on the main thread. A backend with a global event queue (SDL)
 * allows one hub per process.
 */
class IGamepadHub
{
public:
	struct DeviceEvent
	{
		model::HubDevice Device;
		bool bConnected{ false };
	};

	struct PadEvent
	{
		model::DeviceKey Key;
		model::PadButton Button{ model::PadButton::Other };
		bool bPressed{ false };
	};

	using DeviceHandler = TFunction<void(const DeviceEvent&)>;
	using PadHandler = TFunction<void(const PadEvent&)>;

	virtual ~IGamepadHub() = default;

	virtual void SetHandlers(const DeviceHandler& InDevices, const PadHandler& InButtons) = 0;
	virtual void Pump() = 0;
};
} // namespace game::ports
