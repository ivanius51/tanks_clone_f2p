#pragma once

// Adapted from Dear ImGui (MIT, third_party/imgui/LICENSE.txt): ImGui::ButtonBehavior and ImGui::CalcTypematicRepeatAmount.

namespace game::model
{
/** When a held button or key acts again: first after Delay seconds, then every Rate seconds (0: only once). */
struct RepeatRules
{
	float Delay{ 0.275f };
	float Rate{ 0.05f };
};

/** How many times a hold acts while its held time goes from InPrevious to InNow seconds. */
int CountRepeats(float InPrevious, float InNow, const RepeatRules& InRules);

/**
 * One press of a button: it starts on a zone of the button, a release over the button is a click, and a hold that
 * repeats acts on its own instead. The view says where the pointer is; this class decides what the press does.
 */
class PressBehavior
{
public:
	void Press(int InZone);
	void Cancel();
	/** A step of a hold that repeats: true when it acts now. Nothing while the pointer is off the pressed zone. */
	bool Repeat(float InDelta, bool bInOverZone, const RepeatRules& InRules);
	/** Ends the press; true when it is a click. A hold that already repeated is not one. */
	bool Release(bool bInOverButton);

	bool IsHeld() const { return bHeld; }
	/** The zone the press started on; 0 when nothing is held. */
	int GetZone() const { return Zone; }

private:
	float HeldTime{ 0.0f };
	int Zone{ 0 };
	bool bHeld{ false };
	bool bRepeated{ false };
};
} // namespace game::model
