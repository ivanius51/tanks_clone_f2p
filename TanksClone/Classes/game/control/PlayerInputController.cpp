#include "game/control/PlayerInputController.h"

#include "core/GameContext.h"
#include "game/control/CommandsManager.h"
#include "model/player/PlayerSlots.h"

namespace game
{

PlayerInputController::PlayerInputController(const std::size_t InSlot)
	: Slot(InSlot)
	, Controls([InSlot](const ECommandType InCommand)
		  { GameContext::Get<CommandsManager>().AddCommand(InCommand, model::PlayerNameFor(InSlot)); })
{
	Listener = GameContext::Get<InputManager>().AddListener([this](const model::InputEvent& InEvent)
		{
		if (InEvent.Slot == Slot)
		{
			Controls.OnAction(InEvent);
		} });
}

PlayerInputController::~PlayerInputController()
{
	GameContext::Get<InputManager>().RemoveListener(Listener);
}

} // namespace game
