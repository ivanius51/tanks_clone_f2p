#include "model/input/ActionTrigger.h"

#include <algorithm>

namespace game::model
{

namespace
{
	constexpr float AskSeconds{ 1.2f };
	constexpr float DrainSpeed{ 2.0f };
	constexpr std::string_view Names[]{ "press", "release", "down", "double_click", "hold" };
}

bool EnumFromName(const std::string_view InName, ActionTrigger& OutTrigger)
{
	const auto* const Found = std::find(std::begin(Names), std::end(Names), InName);
	if (Found == std::end(Names))
	{
		return false;
	}
	OutTrigger = static_cast<ActionTrigger>(Found - std::begin(Names));
	return true;
}

std::string_view GetTriggerName(const ActionTrigger InTrigger)
{
	return Names[static_cast<std::size_t>(InTrigger)];
}

bool TriggerTracker::Press(const TriggerRules& InRules)
{
	if (bHeld)
	{
		return false;
	}
	bHeld = true;
	bFired = false;
	HeldTime = 0.0f;
	AskTime = 0.0f;
	if (Trigger == ActionTrigger::DoubleClick)
	{
		const bool bSecond{ SinceClick >= 0.0f && SinceClick <= InRules.DoubleClickTime };
		SinceClick = bSecond ? -1.0f : 0.0f;
		return bSecond;
	}
	return Trigger == ActionTrigger::Press || Trigger == ActionTrigger::Down;
}

bool TriggerTracker::Release()
{
	if (!bHeld)
	{
		return false;
	}
	bHeld = false;
	if (Trigger == ActionTrigger::Hold && !bFired)
	{
		AskTime = AskSeconds;
	}
	return Trigger == ActionTrigger::Release;
}

bool TriggerTracker::Advance(const float InDelta, const TriggerRules& InRules)
{
	AskTime = std::max(AskTime - InDelta, 0.0f);
	if (SinceClick >= 0.0f)
	{
		SinceClick += InDelta;
		SinceClick = SinceClick > InRules.DoubleClickTime ? -1.0f : SinceClick;
	}
	if (!bHeld)
	{
		Progress = InRules.HoldTime > 0.0f ? std::max(Progress - InDelta * DrainSpeed / InRules.HoldTime, 0.0f) : 0.0f;
		return false;
	}
	const float Previous{ HeldTime };
	HeldTime += InDelta;
	if (Trigger == ActionTrigger::Down)
	{
		return CountRepeats(Previous, HeldTime, InRules.Repeat) > 0;
	}
	if (Trigger != ActionTrigger::Hold || bFired)
	{
		return false;
	}
	Progress = InRules.HoldTime > 0.0f ? std::min(HeldTime / InRules.HoldTime, 1.0f) : 1.0f;
	bFired = Progress >= 1.0f;
	return bFired;
}

void TriggerTracker::Cancel()
{
	bHeld = false;
	bFired = false;
}

} // namespace game::model
