#include "model/input/NavRepeat.h"

namespace game::model
{

void NavRepeat::OnEvent(const InputEvent& InEvent)
{
	const InputAction Action{ InEvent.Action };
	if (Action != InputAction::UiUp && Action != InputAction::UiDown && Action != InputAction::UiLeft && Action != InputAction::UiRight)
	{
		return;
	}
	if (InEvent.bPressed)
	{
		Held = InEvent;
		Held->bRepeat = true;
		HeldTime = 0.0f;
	}
	else if (Held && Held->Action == Action && Held->Slot == InEvent.Slot)
	{
		Held.reset();
	}
}

std::optional<InputEvent> NavRepeat::Advance(const float InDelta, const RepeatRules& InRules)
{
	if (!Held)
	{
		return std::nullopt;
	}
	const float Previous{ HeldTime };
	HeldTime += InDelta;
	return CountRepeats(Previous, HeldTime, InRules) > 0 ? Held : std::nullopt;
}

} // namespace game::model
