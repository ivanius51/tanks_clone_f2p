// Throwaway spike: SDL2 gamecontroller (no video subsystem) next to a GLFW window, like Cocos desktop.
// Logs add/remove/button events; a virtual joystick simulates hot-plug without hardware.
#include <cstdio>
#include "glfw3.h"
#include "SDL.h"

int main()
{
	if (!glfwInit()) { std::puts("glfwInit failed"); return 1; }
	glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
	GLFWwindow* Window = glfwCreateWindow(320, 240, "spike", nullptr, nullptr);
	glfwMakeContextCurrent(Window);
	std::printf("GLFW window ok: %d\n", Window != nullptr);

	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	if (SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) { std::printf("SDL_Init failed: %s\n", SDL_GetError()); return 2; }
	std::printf("SDL_Init ok, video initialised: %d, real pads now: %d\n", SDL_WasInit(SDL_INIT_VIDEO) != 0, SDL_NumJoysticks());

	SDL_VirtualJoystickDesc Desc;
	SDL_zero(Desc);
	Desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
	Desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
	Desc.naxes = SDL_CONTROLLER_AXIS_MAX;
	Desc.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
	Desc.name = "Spike virtual pad";
	Desc.vendor_id = 0x045e;
	Desc.product_id = 0x028e;

	int Frame = 0;
	int Virtual = -1;
	SDL_GameController* Open = nullptr;
	for (; Frame < 300; ++Frame)
	{
		glfwPollEvents();
		if (Frame == 5) { Virtual = SDL_JoystickAttachVirtualEx(&Desc); std::printf("attach virtual -> %d\n", Virtual); }
		if (Frame == 20 && Open) { SDL_JoystickSetVirtualButton(SDL_GameControllerGetJoystick(Open), SDL_CONTROLLER_BUTTON_A, 1); }
		if (Frame == 25 && Open) { SDL_JoystickSetVirtualAxis(SDL_GameControllerGetJoystick(Open), SDL_CONTROLLER_AXIS_TRIGGERLEFT, 30000); }
		if (Frame == 280) { SDL_JoystickDetachVirtual(Virtual); }
		SDL_Event E;
		while (SDL_PollEvent(&E))
		{
			switch (E.type)
			{
			case SDL_CONTROLLERDEVICEADDED:
				Open = SDL_GameControllerOpen(E.cdevice.which);
				{
					char Guid[40];
					SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(E.cdevice.which), Guid, sizeof(Guid));
					std::printf("[frame %d] ADDED index %d name '%s' guid %s instance %d playerIndex %d\n", Frame, E.cdevice.which,
						SDL_GameControllerName(Open), Guid, (int)SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(Open)), SDL_GameControllerGetPlayerIndex(Open));
				}
				break;
			case SDL_CONTROLLERDEVICEREMOVED:
				std::printf("[frame %d] REMOVED instance %d\n", Frame, E.cdevice.which);
				if (Open) { SDL_GameControllerClose(Open); Open = nullptr; }
				break;
			case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP:
				std::printf("[frame %d] button %s %s\n", Frame, SDL_GameControllerGetStringForButton((SDL_GameControllerButton)E.cbutton.button), E.cbutton.state ? "down" : "up");
				break;
			case SDL_CONTROLLERAXISMOTION:
				std::printf("[frame %d] axis %s %d\n", Frame, SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)E.caxis.axis), E.caxis.value);
				break;
			}
		}
		glfwSwapBuffers(Window);
		SDL_Delay(16);
	}
	std::printf("GLFW still alive: %d\n", !glfwWindowShouldClose(Window));
	SDL_Quit();
	glfwTerminate();
	return 0;
}
