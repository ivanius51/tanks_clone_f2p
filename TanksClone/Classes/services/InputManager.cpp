#include "services/InputManager.h"


#include "core/BuildInfo.h"
#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/input/InputTypes.h"
#include "model/base/Log.h"
#include "ports/IInputSource.h"
#include "services/ResourceManager.h"
#include "templates/TContainers.h"

namespace game
{

namespace
{
	model::InputBindings LoadBindings()
	{
		const FPersistentString Path{ GameContext::Get<ResourceManager>().ResolvePath(ids::configs::Input, model::ResourceKind::Config) };
		model::InputBindings Result{ model::InputBindings::FromConfig(GameContext::Get<ConfigReader>().GetConfig(Path), bHasDebugTools) };
		for (const std::string& Error : Result.GetErrors())
		{
			model::Log::Info("Input config %s: %s", std::string(Path.View()).c_str(), Error.c_str());
		}
		return Result;
	}
}

InputManager::InputManager()
{
	for (std::size_t Slot = 0; Slot < model::MaxPlayerSlots; ++Slot)
	{
		Stacks.PushBack(MakeUnique<model::InputContextStack>(Bindings, model::InputContext::Menu));
		Stacks.Back()->SetSink([this, Slot](const model::InputEvent& InEvent)
			{
			model::InputEvent Tagged{ InEvent };
			Tagged.Slot = Slot;
			Repeat.OnEvent(Tagged);
			Dispatch(Tagged); });
	}
	Router.SetSlotSink([this](const model::SlotChange& InChange)
		{
		if ((InChange.Event == model::SlotEvent::Joined || InChange.Event == model::SlotEvent::Resumed) && InChange.Slot < model::MaxPlayerSlots)
		{
			// The hints of a player who just joined already show their own device.
			SlotDevices[InChange.Slot] = InChange.Device >= model::FirstPadDevice ? model::InputDevice::Gamepad : model::InputDevice::Keyboard;
		}
		if ((InChange.Event == model::SlotEvent::Left || InChange.Event == model::SlotEvent::Suspended) && InChange.Slot < Stacks.Size())
		{
			Stacks[InChange.Slot]->ReleaseAll();
		}
		if (OnSlot)
		{
			OnSlot(InChange);
		} });
	AttachSource();
}

void InputManager::AttachSource()
{
	GameContext::Get().GetInputSource().SetButtonHandler([this](const model::ButtonEvent& InEvent)
		{
		if (InEvent.bPressed)
		{
			LastDevice = InEvent.Button.Device;
		}
		OnButton(InEvent); });
	GameContext::Get().GetInputSource().SetDeviceHandler([this](const model::DeviceChange& InChange)
		{
			if (InChange.bConnected)
			{
				PadFamilies.InsertOrAssign(InChange.Id, InChange.Family);
			}
			Router.OnDeviceChanged(InChange); });
}

void InputManager::OnButton(const model::ButtonEvent& InEvent)
{
	// The bindings are the same for every pad: the pad number only picks the player's slot.
	model::InputButton Bound{ InEvent.Button };
	if (Bound.Device == model::InputDevice::Gamepad)
	{
		Bound.Player = 1;
	}
	if (!InEvent.bPressed)
	{
		Router.RouteRelease(InEvent.Button);
		// The release goes to the slot that took the press, so another device's release never drops this one's held button.
		const std::size_t* const Slot = PressSlots.Find(InEvent.Button);
		if (Slot)
		{
			Stacks[*Slot]->OnButton(Bound, false);
			PressSlots.Remove(InEvent.Button);
		}
		return;
	}
	if (Bound.Device == model::InputDevice::Gamepad)
	{
		// The prompts follow the pad pressed last: a PlayStation pad gets cross and circle, an Xbox pad A and B.
		if (const model::PadFamily* const Family = PadFamilies.Find(model::DeviceOfPadNumber(InEvent.Button.Player)))
		{
			PadFamilyValue = *Family;
		}
	}
	const bool bWasJoining{ Router.IsJoining() };
	const int Slot{ Router.RoutePress(InEvent.Button, Stacks[0]->GetActive() == model::InputContext::Gameplay) };
	if (Slot == model::InputRouter::IgnoredPress && !bWasJoining && Stacks[0]->GetActive() == model::InputContext::Gameplay)
	{
		// A device that drives no slot (a lost pad, a spare keyboard half) can still pause the game.
		for (const model::InputAction Action : Bindings.Find(model::InputContext::Gameplay, Bound))
		{
			if (Action == model::InputAction::Pause)
			{
				PressSlots.InsertOrAssign(InEvent.Button, std::size_t(0));
				Stacks[0]->OnButton(Bound, true);
				return;
			}
		}
	}
	if (Slot >= 0)
	{
		PressSlots.InsertOrAssign(InEvent.Button, static_cast<std::size_t>(Slot));
		SlotDevices[static_cast<std::size_t>(Slot)] = InEvent.Button.Device;
		Stacks[static_cast<std::size_t>(Slot)]->OnButton(Bound, true);
	}
}

model::PlayMode InputManager::GetPlayMode() const
{
	return Router.GetMode();
}

bool InputManager::IsSlotTaken(const std::size_t InSlot) const
{
	return InSlot == 0 || Router.IsSlotTaken(InSlot);
}

void InputManager::StartJoin()
{
	Router.StartJoin();
}

void InputManager::ToggleJoin()
{
	Router.ToggleJoin();
}

void InputManager::SetJoinDuringPlay(const bool bInEnabled)
{
	Router.SetJoinDuringPlay(bInEnabled);
}

bool InputManager::IsJoinDuringPlay() const
{
	return Router.IsJoinDuringPlay();
}

void InputManager::SetPlayersAtStart(const std::size_t InCount)
{
	Router.SetPlayersAtStart(InCount);
}

std::size_t InputManager::GetPlayersAtStart() const
{
	return Router.GetPlayersAtStart();
}

void InputManager::OnLevelStart()
{
	Router.OnLevelStart();
}

void InputManager::Update(const float InDelta)
{
	model::InputButton Held;
	if (!Router.Tick(InDelta, Held))
	{
		return;
	}
	// The held key was playing as player 1 until now: let it go, it belongs to the new player.
	if (const std::size_t* const Slot = PressSlots.Find(Held))
	{
		Stacks[*Slot]->OnButton(Held, false);
		PressSlots.Remove(Held);
	}
}

bool InputManager::TakeMenuOffer(model::DeviceId& OutDevice)
{
	return Router.TakeMenuOffer(OutDevice);
}

bool InputManager::ConfirmJoin(const model::DeviceId InDevice)
{
	return Router.ConfirmJoin(InDevice);
}

model::DeviceId InputManager::GetDeviceOfSlot(const std::size_t InSlot) const
{
	return Router.GetDeviceOfSlot(InSlot);
}

void InputManager::ReleaseMainSeat()
{
	Router.ReleaseMainSeat();
}

bool InputManager::HasSparePad() const
{
	return Router.HasSparePad();
}

bool InputManager::IsSlotSuspended(const std::size_t InSlot) const
{
	return Router.IsSlotSuspended(InSlot);
}

void InputManager::CancelJoin()
{
	Router.CancelJoin();
}

bool InputManager::IsJoining() const
{
	return Router.IsJoining();
}

void InputManager::UnbindSlot(const std::size_t InSlot)
{
	Router.Unbind(InSlot);
}

void InputManager::SetSolo()
{
	Router.SetSolo();
}

void InputManager::SetSlotHandler(const SlotHandler& InHandler)
{
	OnSlot = InHandler;
}

void InputManager::ReleaseAll()
{
	for (const TUniquePtr<model::InputContextStack>& Stack : Stacks)
	{
		Stack->ReleaseAll();
	}
}

void InputManager::Trigger(const model::InputAction InAction)
{
	// A click comes from the mouse side, never from a pad: screens that care must not read it as one.
	Dispatch(model::InputEvent{ InAction, true, 0, model::InputDevice::Keyboard });
	Dispatch(model::InputEvent{ InAction, false, 0, model::InputDevice::Keyboard });
}

void InputManager::RepeatHeld(const float InDelta, const model::RepeatRules& InRules)
{
	if (const std::optional<model::InputEvent> Again = Repeat.Advance(InDelta, InRules))
	{
		Dispatch(*Again);
	}
}

void InputManager::Init()
{
	ReleaseAll();
	Bindings = LoadBindings();
}

InputManager::~InputManager()
{
	GameContext::Get().GetInputSource().SetButtonHandler(nullptr);
	GameContext::Get().GetInputSource().SetDeviceHandler(nullptr);
}

InputManager::ListenerId InputManager::AddListener(const ActionHandler& InHandler)
{
	Listeners.InsertOrAssign(NextListenerId, InHandler);
	return NextListenerId++;
}

void InputManager::RemoveListener(const ListenerId InId)
{
	Listeners.Remove(InId);
}

model::InputContextStack::ContextId InputManager::PushContext(const model::InputContext InContext)
{
	model::InputContextStack::ContextId Id{ 0 };
	for (const TUniquePtr<model::InputContextStack>& Stack : Stacks)
	{
		Id = Stack->Push(InContext);
	}
	return Id;
}

void InputManager::RemoveContext(const model::InputContextStack::ContextId InId)
{
	for (const TUniquePtr<model::InputContextStack>& Stack : Stacks)
	{
		Stack->Remove(InId);
	}
}

model::InputContext InputManager::GetActiveContext() const
{
	return Stacks[0]->GetActive();
}

bool InputManager::IsHeld(const model::InputAction InAction, const std::size_t InSlot) const
{
	return InSlot < Stacks.Size() && Stacks[InSlot]->IsHeld(InAction);
}

const model::InputBindings& InputManager::GetBindings() const
{
	return Bindings;
}

const model::InputButton* InputManager::FindSlotButton(const model::InputContext InContext, const model::InputAction InAction, const std::size_t InSlot) const
{
	const model::InputDevice Device{ GetLastDevice(InSlot) };
	if (Device == model::InputDevice::Keyboard && Router.GetMode() == model::PlayMode::Local && InSlot < model::MaxPlayerSlots)
	{
		const model::DeviceId SlotDevice{ Router.GetDeviceOfSlot(InSlot) };
		for (const model::InputButton& Button : Bindings.GetButtons(InContext, InAction))
		{
			if (Button.Device == model::InputDevice::Keyboard && model::InputRouter::DeviceOf(Button) == SlotDevice)
			{
				return &Button;
			}
		}
	}
	return Bindings.FindButton(InContext, InAction, Device);
}

std::string InputManager::GetButtonLabel(const model::InputContext InContext, const model::InputAction InAction, const std::size_t InSlot) const
{
	const model::InputButton* const Button = FindSlotButton(InContext, InAction, InSlot);
	return Button ? Bindings.GetLabel(*Button) : std::string();
}

std::string InputManager::GetButtonIcon(const model::InputContext InContext, const model::InputAction InAction, const std::size_t InSlot) const
{
	const model::InputButton* const Button = FindSlotButton(InContext, InAction, InSlot);
	return Button ? model::GetPromptFrame(*Button, PadFamilyValue) : std::string();
}

void InputManager::SetPadFamily(const model::PadFamily InFamily)
{
	PadFamilyValue = InFamily;
}

model::PadFamily InputManager::GetPadFamily() const
{
	return PadFamilyValue;
}

model::InputDevice InputManager::GetLastDevice(const std::size_t InSlot) const
{
	// Alone, every device drives the one player, so the last one pressed counts; with two players each has their own.
	if (Router.GetMode() == model::PlayMode::Local && InSlot < model::MaxPlayerSlots)
	{
		return SlotDevices[InSlot];
	}
	return LastDevice;
}

void InputManager::Dispatch(const model::InputEvent& InEvent)
{
	// A handler may add or remove listeners (a scene switch, a new overlay): only those present now get this event.
	TArray<ListenerId> Current;
	Current.Reserve(Listeners.Size());
	for (const auto& Entry : Listeners)
	{
		Current.PushBack(Entry.Key);
	}
	for (const ListenerId Id : Current)
	{
		auto* const Found = Listeners.Find(Id);
		if (Found)
		{
			const ActionHandler Handler{ *Found };
			Handler(InEvent);
		}
	}
}

} // namespace game
