#include "game/control/CommandsManager.h"

#include "core/GameContext.h"
#include "game/ObjectsFactory.h"

namespace game
{

void CommandsManager::AddCommand(const ECommandType InType, std::string_view InTarget, const model::JsonValue::Object& InData)
{
	Commands.emplace_back(InType, InTarget, InData);
}

void CommandsManager::AddCommand(const ECommandType InType, const EObjectType InTarget, const model::JsonValue::Object& InData)
{
	Commands.emplace_back(InType, InTarget, InData);
}

void CommandsManager::AddCommand(const GameCommand& InCommand)
{
	Commands.push_back(InCommand);
}

void CommandsManager::ForceSend()
{
	// Handlers may queue new commands: those are delivered on the next frame.
	std::deque<GameCommand> CurrentPending;
	CurrentPending.swap(Commands);

	for (const auto& CurrentCommand : CurrentPending)
	{
		Deliver(CurrentCommand);
	}
}

void CommandsManager::Deliver(const GameCommand& InCommand) const
{
	auto& Factory{ GameContext::Get<ObjectsFactory>() };

	if (!InCommand.GetTarget().empty())
	{
		FGameObjectHandle Receiver{ Factory.FindObject(InCommand.GetTarget(), InCommand.GetTargetType()) };
		if (Receiver)
		{
			Receiver->OnCommandReceived(InCommand);
		}
	}
	else if (InCommand.GetTargetType() != EObjectType::Undefined)
	{
		// No name: broadcast to every object of the type.
		Factory.ForEachObject(InCommand.GetTargetType(),
			[&InCommand](const FGameObjectHandle& InObject)
			{ InObject->OnCommandReceived(InCommand); });
	}
}

} // namespace game
