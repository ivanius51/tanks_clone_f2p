#include "model/ui/PressBehavior.h"

namespace game::model
{

int CountRepeats(const float InPrevious, const float InNow, const RepeatRules& InRules)
{
	if (InPrevious >= InNow || InNow < InRules.Delay)
	{
		return 0;
	}
	if (InRules.Rate <= 0.0f)
	{
		return InPrevious < InRules.Delay ? 1 : 0;
	}
	const int Before{ InPrevious < InRules.Delay ? -1 : static_cast<int>((InPrevious - InRules.Delay) / InRules.Rate) };
	return static_cast<int>((InNow - InRules.Delay) / InRules.Rate) - Before;
}

void PressBehavior::Press(const int InZone)
{
	HeldTime = 0.0f;
	Zone = InZone;
	bHeld = true;
	bRepeated = false;
}

void PressBehavior::Cancel()
{
	Zone = 0;
	bHeld = false;
}

bool PressBehavior::Repeat(const float InDelta, const bool bInOverZone, const RepeatRules& InRules)
{
	if (!bHeld)
	{
		return false;
	}
	const float Previous{ HeldTime };
	HeldTime += InDelta;
	// A long frame acts once, not once per missed step.
	const bool bActs{ bInOverZone && CountRepeats(Previous, HeldTime, InRules) > 0 };
	bRepeated = bRepeated || bActs;
	return bActs;
}

bool PressBehavior::Release(const bool bInOverButton)
{
	const bool bClick{ bHeld && bInOverButton && !bRepeated };
	Cancel();
	return bClick;
}

} // namespace game::model
