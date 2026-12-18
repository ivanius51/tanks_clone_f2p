#include "tests/unit/headless/HeadlessHelpers.h"

#include <algorithm>

#include "core/GameConstants.h"

namespace game::tests
{
model::BuffDef MakeBuff(const std::string_view InId, const float InDuration)
{
	model::BuffDef CurrentDef;
	CurrentDef.Id = FPersistentString{ InId };
	CurrentDef.Duration = InDuration;
	return CurrentDef;
}

LevelData ValidLevel()
{
	LevelData CurrentLevel{ LevelLoader::CreateEmpty() };
	CurrentLevel.Rows[GridRows - 1][2] = tiles::PlayerSpawn;
	CurrentLevel.Rows[0][0] = tiles::EnemySpawn;
	return CurrentLevel;
}

bool Contains(const TArray<std::string>& InList, const std::string_view InItem)
{
	return std::find(InList.begin(), InList.end(), InItem) != InList.end();
}
} // namespace game::tests
