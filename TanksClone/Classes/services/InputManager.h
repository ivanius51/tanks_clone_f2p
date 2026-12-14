#pragma once

#include <string>

#include "model/input/InputBindings.h"
#include "model/input/InputContextStack.h"
#include "model/input/InputRouter.h"
#include "model/input/NavRepeat.h"
#include "model/input/PromptIcons.h"
#include "model/player/PlayerSlots.h"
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
	/** Solo: every device drives player 1. Local: each bound device drives its own slot (see model::InputRouter). */
	model::PlayMode GetPlayMode() const;
	/** A device holds the slot (also while it is lost); slot 0 is always taken. */
	bool IsSlotTaken(std::size_t InSlot) const;
	/** Waits for another player's device: the next device that is not bound takes the next free slot; a bound device is unbound. */
	void StartJoin();
	void CancelJoin();
	/** The co-op button: listens, or cancels when it already listens. */
	void ToggleJoin();
	/** Setting "Join during play" (default on): an unbound pad's Start, or the unused keyboard half's Enter/Tab, joins at once. */
	void SetJoinDuringPlay(bool bInEnabled);
	bool IsJoinDuringPlay() const;
	/** The main menu's "PLAYERS: 1 / 2"; call OnLevelStart() when a level starts or restarts: with 2 it opens listening. */
	void SetPlayersAtStart(std::size_t InCount);
	std::size_t GetPlayersAtStart() const;
	void OnLevelStart();
	/** Called every gameplay frame: a held keyboard join key counts down. */
	void Update(float InDelta);
	bool HasSparePad() const;
	/** See model::InputRouter: a free pad asked to join from a menu. */
	bool TakeMenuOffer(model::DeviceId& OutDevice);
	bool ConfirmJoin(model::DeviceId InDevice);
	void ReleaseMainSeat();
	model::DeviceId GetDeviceOfSlot(std::size_t InSlot) const;
	bool IsSlotSuspended(std::size_t InSlot) const;
	bool IsJoining() const;
	/** Frees a secondary slot (Solo when none is left), or all of them. */
	void UnbindSlot(std::size_t InSlot);
	void SetSolo();
	/** A device took a slot or lost it: the game creates or removes that player's tank (a freed slot's held actions are released first). */
	using SlotHandler = TFunction<void(const model::SlotChange&)>;
	void SetSlotHandler(const SlotHandler& InHandler);
	void ReleaseAll();
	/** Raises the action as a button pressed and let go would (a clicked hint). The last-used device stays, so prompts do not change. */
	void Trigger(model::InputAction InAction);
	/** Called every drawn frame, also while paused: a held menu direction acts again. */
	void RepeatHeld(float InDelta, const model::RepeatRules& InRules);

	const model::InputBindings& GetBindings() const;
	/** The label of the action's button on the device the player of the slot uses (the key hints of each player). */
	std::string GetButtonLabel(model::InputContext InContext, model::InputAction InAction, std::size_t InSlot = 0) const;
	/** Sprite name of the prompt picture for that button; empty when there is none (show GetButtonLabel then). */
	std::string GetButtonIcon(model::InputContext InContext, model::InputAction InAction, std::size_t InSlot = 0) const;
	void SetPadFamily(model::PadFamily InFamily);
	model::PadFamily GetPadFamily() const;
	/** Solo: the device pressed last. Local: the device that slot's player pressed last, so each player's hints follow their own device. */
	model::InputDevice GetLastDevice(std::size_t InSlot = 0) const;

private:
	void OnButton(const model::ButtonEvent& InEvent);
	void Dispatch(const model::InputEvent& InEvent);

	model::InputBindings Bindings;
	/** One stack per player slot: each holds its own pressed buttons, all share the pushed contexts. */
	TArray<TUniquePtr<model::InputContextStack>> Stacks;
	model::InputRouter Router;
	/** The slot that took each pressed button, so its release goes to the same stack. */
	TMap<model::InputButton, std::size_t> PressSlots;
	SlotHandler OnSlot;
	model::NavRepeat Repeat;
	TMap<ListenerId, ActionHandler> Listeners;
	ListenerId NextListenerId{ 1 };
	model::InputDevice LastDevice{ model::InputDevice::Keyboard };
	// The button this slot's own device uses for the action: in co-op the two keyboard halves each get their own key.
	const model::InputButton* FindSlotButton(model::InputContext InContext, model::InputAction InAction, std::size_t InSlot) const;

	model::PadFamily PadFamilyValue{ model::PadFamily::Xbox };
	/** The look of each connected pad, so the prompts match the one in the player's hands. */
	TMap<model::DeviceId, model::PadFamily> PadFamilies;
	model::InputDevice SlotDevices[model::MaxPlayerSlots] = {};
};
} // namespace game
