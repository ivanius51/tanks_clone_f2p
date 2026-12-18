#pragma once

#include "model/stats/Stats.h"
#include "templates/TContainers.h"

namespace game::model
{
class IConfigNode;
}

namespace game
{
/** The only place that knows the layout of stat modifiers in configs; game code gets plain StatModifier lists. */
class StatsLoader
{
public:
	static TArray<model::StatModifier> ReadModifiers(const model::IConfigNode& InNode);
	static bool ReadModifier(const model::IConfigNode& InNode, model::StatModifier& OutModifier);
};
} // namespace game
