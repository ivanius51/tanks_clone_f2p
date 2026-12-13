#include "model/input/InputContextStack.h"
#include "templates/TContainers.h"

#include <algorithm>

namespace game::model
{

namespace
{
	constexpr InputContextStack::ContextId BaseId{ 0 };
}

InputContextStack::InputContextStack(const InputBindings& InBindings, const InputContext InBase)
	: Bindings(InBindings)
{
	Stack.PushBack({ BaseId, InBase });
}

void InputContextStack::SetSink(const EventSink& InSink)
{
	Sink = InSink;
}

InputContextStack::ContextId InputContextStack::Push(const InputContext InContext)
{
	const bool bTopChanges{ GetActive() != InContext };
	if (bTopChanges)
	{
		ReleaseAll();
	}
	Stack.PushBack({ NextId, InContext });
	return NextId++;
}

void InputContextStack::Remove(const ContextId InId)
{
	if (InId == BaseId)
	{
		return;
	}
	const auto Found = std::find_if(Stack.begin(), Stack.end(), [InId](const Entry& InEntry)
		{ return InEntry.Id == InId; });
	if (Found == Stack.end())
	{
		return;
	}
	const InputContext ActiveBefore{ GetActive() };
	Stack.Erase(Found);
	if (GetActive() != ActiveBefore)
	{
		ReleaseAll();
	}
}

InputContext InputContextStack::GetActive() const
{
	return Stack.Back().Context;
}

void InputContextStack::OnButton(const InputButton& InButton, const bool bInPressed)
{
	if (!bInPressed)
	{
		auto* const Held = HeldButtons.Find(InButton);
		if (!Held)
		{
			return;
		}
		const TArray<InputAction> Actions{ *Held };
		HeldButtons.Remove(InButton);
		for (const InputAction Action : Actions)
		{
			int& Count{ HeldCount[static_cast<std::size_t>(Action)] };
			Count = std::max(0, Count - 1);
			if (Count == 0)
			{
				Emit(Action, false, InButton.Device);
			}
		}
		return;
	}

	if (HeldButtons.Find(InButton) != nullptr)
	{
		return;
	}
	TArray<InputAction> Actions{ Bindings.Find(GetActive(), InButton) };
	const TArray<InputAction>& DebugActions{ Bindings.Find(InputContext::Debug, InButton) };
	Actions.Insert(Actions.end(), DebugActions.begin(), DebugActions.end());
	if (Actions.IsEmpty())
	{
		return;
	}
	HeldButtons.InsertOrAssign(InButton, Actions);
	for (const InputAction Action : Actions)
	{
		if (HeldCount[static_cast<std::size_t>(Action)]++ == 0)
		{
			Emit(Action, true, InButton.Device);
		}
	}
}

bool InputContextStack::IsHeld(const InputAction InAction) const
{
	return InAction != InputAction::Count && HeldCount[static_cast<std::size_t>(InAction)] > 0;
}

void InputContextStack::ReleaseAll()
{
	HeldButtons.Clear();
	for (std::size_t Index = 0; Index < InputActionCount; ++Index)
	{
		if (HeldCount[Index] > 0)
		{
			HeldCount[Index] = 0;
			Emit(static_cast<InputAction>(Index), false, InputDevice::Keyboard);
		}
	}
}

void InputContextStack::Emit(const InputAction InAction, const bool bInPressed, const InputDevice InDevice) const
{
	if (Sink)
	{
		Sink(InputEvent{ InAction, bInPressed, 0, InDevice });
	}
}

} // namespace game::model
