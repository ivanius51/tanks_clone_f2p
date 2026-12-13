#pragma once


#include "core/ObjectEnums.h"
#include "model/input/InputBindings.h"
#include "templates/TFunction.h"
#include "templates/TContainers.h"

namespace game
{
/**
 * Turns gameplay input actions into player commands. It remembers the movement actions that are held, so releasing
 * the newest one goes back to the one still held, and keeps firing while Fire is held.
 * Knows nothing about keys or the engine: actions arrive as model::InputEvent and commands leave through a function.
 */
class PlayerControls
{
public:
	using CommandSink = TFunction<void(ECommandType)>;

	explicit PlayerControls(const CommandSink& InSink);

	void OnAction(const model::InputEvent& InEvent);
	void ReleaseAll();
	void SetLocked(bool bInLocked);
	bool IsLocked() const;

	bool IsFireHeld() const;
	bool IsMoveHeld() const;

private:
	void OnPressed(model::InputAction InAction);
	void OnReleased(model::InputAction InAction);

	CommandSink Sink;
	TArray<model::InputAction> HeldMoves;
	bool bFireHeld{ false };
	bool bLocked{ false };
};
} // namespace game
