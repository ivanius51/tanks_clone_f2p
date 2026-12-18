#pragma once

#include <map>
#include <string>
#include <string_view>

#include "model/stats/Buff.h"
#include "model/base/ConfigCatalog.h"
#include "model/base/MathTypesFwd.h"
#include "templates/TContainers.h"

namespace game
{
/** All buffs the game knows. */
class BuffCatalog
{
public:
	BuffCatalog() = default;
	~BuffCatalog() = default;
	BuffCatalog(const BuffCatalog&) = delete;
	BuffCatalog& operator=(const BuffCatalog&) = delete;

	void Init();
	const model::BuffDef* Find(std::string_view InId) const;

private:
	model::ConfigCatalog<model::BuffDef> Buffs;
};
} // namespace game
