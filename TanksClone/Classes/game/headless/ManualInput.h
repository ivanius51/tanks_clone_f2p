#pragma once

#include "model/input/InputTypes.h"
#include "ports/IInputSource.h"

namespace game::headless
{
/** An input source nothing in the engine feeds: a window or a test calls Send, and the bindings turn the keys into the player's commands. */
class ManualInputSource final : public ports::IInputSource
{
public:
	void SetButtonHandler(const ButtonHandler& InHandler) override { Handler = InHandler; }

	void Send(const model::Key InKey, const bool bInPressed) const
	{
		if (Handler)
		{
			Handler(model::ButtonEvent{ model::InputButton::FromKey(InKey), bInPressed });
		}
	}

private:
	ButtonHandler Handler;
};
} // namespace game::headless
