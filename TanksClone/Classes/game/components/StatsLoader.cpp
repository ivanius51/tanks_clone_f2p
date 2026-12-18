#include "game/components/StatsLoader.h"

#include "model/base/Log.h"
#include "templates/TContainers.h"

namespace game
{

TArray<model::StatModifier> StatsLoader::ReadModifiers(const model::IConfigNode& InNode)
{
	TArray<model::StatModifier> Result;
	Result.Reserve(InNode.GetItemCount());
	for (std::size_t Index = 0; Index < InNode.GetItemCount(); ++Index)
	{
		model::StatModifier Modifier;
		if (ReadModifier(*InNode.GetItem(Index), Modifier))
		{
			Result.PushBack(Modifier);
		}
		else
		{
			model::Log::Error("Stats: unknown stat in a modifier");
		}
	}
	return Result;
}

bool StatsLoader::ReadModifier(const model::IConfigNode& InNode, model::StatModifier& OutModifier)
{
	model::StatModifier Modifier;
	if (!InNode.TryRead("stat", Modifier.Stat))
	{
		return false;
	}
	Modifier.Add = InNode.GetValueOr("add", 0.0f);
	Modifier.Mul = InNode.GetValueOr("mul", 1.0f);
	OutModifier = Modifier;
	return true;
}

} // namespace game
