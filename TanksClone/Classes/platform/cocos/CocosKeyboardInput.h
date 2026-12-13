#pragma once

#include "cocos2d.h"

#include "model/input/DeviceRegistry.h"
#include "platform/win32/XInputGamepad.h"
#include "ports/IGamepadHub.h"
#include "ports/IInputSource.h"
#include "templates/TUniquePtr.h"

namespace game::view::cocos
{

/**
 * IInputSource over the engine's keyboard events (engine key codes into keyboard buttons) and the gamepads polled every
 * frame: an SDL hub (TANKS_SDL_INPUT, device ids from the DeviceRegistry) or, without it, the XInput pads.
 */
class CocosKeyboardInput final : public ports::IInputSource
{
public:
	CocosKeyboardInput();
	~CocosKeyboardInput() override;
	CocosKeyboardInput(const CocosKeyboardInput&) = delete;
	CocosKeyboardInput& operator=(const CocosKeyboardInput&) = delete;

	void SetButtonHandler(const ButtonHandler& InHandler) override;
	void SetDeviceHandler(const DeviceHandler& InHandler) override;

	static model::Key ToKey(cocos2d::EventKeyboard::KeyCode InKeyCode);

private:
	void Send(cocos2d::EventKeyboard::KeyCode InKeyCode, bool bInPressed) const;

	ButtonHandler Handler;
	DeviceHandler OnDevice;
	win32::XInputGamepad Gamepads;
	/** Backends of this adapter: gives each pad its game device id (the pad number of its buttons is that id counted from the first pad). */
	TUniquePtr<ports::IGamepadHub> Hub;
	model::DeviceRegistry Devices;
	cocos2d::EventListenerKeyboard* KeyListener{ nullptr };
	cocos2d::EventListenerCustom* PollListener{ nullptr };
};

} // namespace game::view::cocos
