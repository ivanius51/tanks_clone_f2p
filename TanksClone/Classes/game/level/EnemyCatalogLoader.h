#pragma once

#include <string>
#include <string_view>

#include "game/level/EnemyCatalog.h"

namespace game::model
{
class IConfigNode;
}

namespace game
{
/** The only place that knows the layout of an enemy config; the catalog gets plain EnemyDef values. */
class EnemyCatalogLoader
{
public:
	static EnemyDef ReadEnemy(const model::IConfigNode& InNode, std::string_view InConfigId);
	static std::string IdFromConfigId(std::string_view InConfigId);
};
} // namespace game
