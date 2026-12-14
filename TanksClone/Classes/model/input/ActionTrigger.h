#pragma once

#include <string_view>

#include "model/ui/PressBehavior.h"

// Timing follows Dear ImGui (MIT, third_party/imgui/LICENSE.txt): MouseDownDuration, IsMouseDoubleClicked, key repeat.

namespace game::model
{
/** How an input has to be given for its action to happen. */
enum class ActionTrigger
{
	Press,
	Release,
	Down,
	DoubleClick,
	Hold
};

bool EnumFromName(std::string_view InName, ActionTrigger& OutTrigger);
std::string_view GetTriggerName(ActionTrigger InTrigger);

struct TriggerRules
{
	float HoldTime{ 0.8f };
	float DoubleClickTime{ 0.3f };
	/** A Down action acts again at this pace. */
	RepeatRules Repeat;
};

/**
 * One action's trigger: takes presses, releases and time, says when the action fires and how far a hold is. A hold that
 * is let go early drains back and asks the view to show for a while that holding is needed.
 */
class TriggerTracker
{
public:
	void SetTrigger(ActionTrigger InTrigger) { Trigger = InTrigger; }
	ActionTrigger GetTrigger() const { return Trigger; }

	/** True when the action fires now. */
	bool Press(const TriggerRules& InRules);
	bool Release();
	bool Advance(float InDelta, const TriggerRules& InRules);
	/** Drops the press without firing or asking to hold. */
	void Cancel();

	bool IsHeld() const { return bHeld; }
	/** 0..1 of a hold. */
	float GetProgress() const { return Progress; }
	bool IsAskingToHold() const { return AskTime > 0.0f; }
	bool IsIdle() const { return !bHeld && Progress <= 0.0f && AskTime <= 0.0f && SinceClick < 0.0f; }

private:
	ActionTrigger Trigger{ ActionTrigger::Press };
	float HeldTime{ 0.0f };
	float Progress{ 0.0f };
	float AskTime{ 0.0f };
	/** Seconds since a first click that waits for its second; negative: none. */
	float SinceClick{ -1.0f };
	bool bHeld{ false };
	bool bFired{ false };
};
} // namespace game::model
