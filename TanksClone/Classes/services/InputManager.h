#pragma once

#include <map>
#include <string>

#include "model/input/InputBindings.h"
#include "model/input/InputContextStack.h"
#include "model/input/InputRouter.h"
#include "templates/TUniquePtr.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game
{
/**
 * The player's input: reads the bindings (configs/input/input.json), keeps the stack of input contexts and turns the
 * buttons of the input port into action events for the listeners. A scene pushes its context while it is shown;
 * pause and options push Menu, so nothing reaches gameplay below them.
 */
class InputManager
{
public:
	using ListenerId = int;
	using ActionHandler = TFunction<void(const model::InputEvent&), UiCallbackInlineSize>;

	InputManager();
	~InputManager();
	InputManager(const InputManager&) = delete;
	InputManager& operator=(const InputManager&) = delete;

	void Init();
	/** Listens to the context's current input source (again, after it was changed). */
	void AttachSource();

	ListenerId AddListener(const ActionHandler& InHandler);
	void RemoveListener(ListenerId InId);

	model::InputContextStack::ContextId PushContext(model::InputContext InContext);
	void RemoveContext(model::InputContextStack::ContextId InId);
	model::InputContext GetActiveContext() const;
	bool IsHeld(model::InputAction InAction, std::size_t InSlot = 0) const;
	/** How many players share the input: with more than one, gameplay buttons go to the slot of their device. */
	void SetPlayerCount(std::size_t InCount);
	void ReleaseAll();

	const model::InputBindings& GetBindings() const;
	std::string GetButtonLabel(model::InputContext InContext, model::InputAction InAction) const;
	model::InputDevice GetLastDevice() const;

private:
	void OnButton(const model::ButtonEvent& InEvent);
	void Dispatch(const model::InputEvent& InEvent);

	model::InputBindings Bindings;
	/** One stack per player slot: each holds its own pressed buttons, all share the pushed contexts. */
	TArray<TUniquePtr<model::InputContextStack>> Stacks;
	model::InputRouter Router;
	TMap<ListenerId, ActionHandler> Listeners;
	ListenerId NextListenerId = 1;
	model::InputDevice LastDevice = model::InputDevice::Keyboard;
};
} // namespace game
