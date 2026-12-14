#pragma once

#include <optional>

#include "model/input/InputBindings.h"
#include "model/ui/PressBehavior.h"

namespace game::model
{
/**
 * A held direction in the menus acts again and again. Fed with every action event; the newest direction pressed is the
 * one that repeats, until its release.
 */
class NavRepeat
{
public:
	void OnEvent(const InputEvent& InEvent);
	/** The event to raise again after this step of time; none while nothing is due. */
	std::optional<InputEvent> Advance(float InDelta, const RepeatRules& InRules);

private:
	std::optional<InputEvent> Held;
	float HeldTime{ 0.0f };
};
} // namespace game::model
