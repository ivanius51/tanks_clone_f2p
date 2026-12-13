#include "game/level/LevelLoader.h"

#include <algorithm>


#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/Log.h"
#include "ports/IStorage.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/LevelDataLoader.h"
#include "model/progression/CampaignList.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"
#include "templates/TContainers.h"

namespace game
{

namespace
{
	constexpr const char* CustomFile = "custom_level.json";
	constexpr const char* StoredCustomId = "custom_level";
	constexpr const char* DefaultEnemy = "Basic";

	template <typename T>
	bool Contains(const TArray<T>& InList, const T& InItem)
	{
		return std::find(InList.begin(), InList.end(), InItem) != InList.end();
	}
}

namespace
{
	TArray<std::string> CampaignLevelPaths()
	{
		TArray<std::string> Paths;
		// named: a loop over GetLevelIds() of a temporary list would read it after it is gone
		const model::CampaignList Campaign{ model::CampaignList::FromConfig(config_refs::GetConfig(ids::configs::Campaign)) };
		for (const std::string& Id : Campaign.GetLevelIds())
		{
			const FPersistentString Path{ config_refs::ResolveName(Id) };
			if (!Path.IsEmpty())
			{
				Paths.EmplaceBack(Path.View());
			}
		}
		if (Paths.IsEmpty())
		{
			model::Log::Error("LevelLoader: the campaign list is empty, using every level id in order");
			return config_refs::ListGroup(ids::config_groups::Levels);
		}
		return Paths;
	}
}

int LevelLoader::GetBuiltinCount()
{
	return static_cast<int>(CampaignLevelPaths().Size());
}

std::string LevelLoader::BuiltinId(const int InIndex)
{
	const TArray<std::string> Levels{ CampaignLevelPaths() };
	return InIndex >= 0 && InIndex < static_cast<int>(Levels.Size()) ? Levels[InIndex] : std::string();
}

bool LevelLoader::Load(const std::string& InConfigId, LevelData& InLevel)
{
	if (!GameContext::Get<ConfigReader>().HasConfig(InConfigId))
	{
		return false;
	}
	LevelData CurrentLevel;
	if (!LevelDataLoader::ReadLevel(GameContext::Get<ConfigReader>().GetConfig(InConfigId), CurrentLevel))
	{
		return false;
	}

	TArray<FPersistentString> KnownEnemies;
	for (const FPersistentString CurrentId : CurrentLevel.EnemyIds)
	{
		if (GameContext::Get<EnemyCatalog>().Find(CurrentId.View()))
		{
			KnownEnemies.PushBack(CurrentId);
		}
		else
		{
			model::Log::Error("LevelLoader: unknown enemy %s in %s", std::string(CurrentId.View()).c_str(), InConfigId.c_str());
		}
	}
	if (KnownEnemies.IsEmpty())
	{
		KnownEnemies.PushBack(FPersistentString{ DefaultEnemy });
	}
	CurrentLevel.EnemyIds = KnownEnemies;

	const std::string Problem{ Validate(CurrentLevel) };
	if (!Problem.empty())
	{
		model::Log::Error("LevelLoader: invalid level %s: %s", InConfigId.c_str(), Problem.c_str());
		return false;
	}
	InLevel = CurrentLevel;
	return true;
}

std::string LevelLoader::CustomId()
{
	return StoredCustomId;
}

bool LevelLoader::HasCustom()
{
	return GameContext::Get().GetStorage().Exists(CustomFile);
}

bool LevelLoader::LoadCustom(LevelData& InLevel)
{
	const std::optional<std::string> Text{ GameContext::Get().GetStorage().ReadText(CustomFile) };
	return Text && GameContext::Get<ConfigReader>().LoadConfigText(*Text, StoredCustomId) && Load(StoredCustomId, InLevel);
}

bool LevelLoader::SaveCustom(const LevelData& InLevel)
{
	return GameContext::Get().GetStorage().WriteText(CustomFile, ToJson(InLevel));
}

LevelData LevelLoader::CreateEmpty()
{
	LevelData CurrentLevel;
	CurrentLevel.Name = "CUSTOM_LEVEL";
	CurrentLevel.Rows.Assign(GridRows, std::string(GridColumns, tiles::Empty));
	CurrentLevel.EnemyIds.PushBack(FPersistentString{ DefaultEnemy });
	return CurrentLevel;
}

std::string LevelLoader::Validate(const LevelData& InLevel)
{
	return Validate(InLevel, GameContext::Get<LevelLegendManager>().Get());
}

std::string LevelLoader::Validate(const LevelData& InLevel, const model::LevelLegend& InLegend)
{
	if (InLevel.Rows.IsEmpty() || static_cast<int>(InLevel.Rows.Size()) < MinMapSide || static_cast<int>(InLevel.Rows.Size()) > MaxMapSide)
	{
		return "LEVEL_ERROR_SIZE";
	}
	const std::size_t Columns{ InLevel.Rows.Front().size() };
	if (static_cast<int>(Columns) < MinMapSide || static_cast<int>(Columns) > MaxMapSide)
	{
		return "LEVEL_ERROR_SIZE";
	}
	for (const auto& Row : InLevel.Rows)
	{
		if (Row.size() != Columns)
		{
			return "LEVEL_ERROR_SIZE";
		}
	}

	const model::LegendScan Scan{ InLegend.Scan(InLevel.Rows) };
	if (Scan.bUnknownTile || Scan.bUniqueRepeated)
	{
		return "LEVEL_ERROR_TILE";
	}
	if (Scan.Players.Size() != 1)
	{
		return "LEVEL_ERROR_PLAYER";
	}
	if (Scan.Spawners.IsEmpty() || InLevel.TotalEnemies < 1 || InLevel.MaxAlive < 1)
	{
		return "LEVEL_ERROR_ENEMY";
	}

	// Waves may only use spawners that are on the map.
	for (const auto& CurrentWave : InLevel.Waves)
	{
		for (const auto& CurrentEntry : CurrentWave.Entries)
		{
			if (Scan.SpawnerTiles.find(CurrentEntry.Spawner) == std::string::npos)
			{
				return "LEVEL_ERROR_ENEMY";
			}
		}
	}

	const model::GridPath Grid{ BuildPathGrid(InLevel, InLegend) };
	for (const model::GridCell& Spawner : Scan.Spawners)
	{
		if (!Grid.IsReachable(Spawner, Scan.Players.Front()))
		{
			return "LEVEL_ERROR_BLOCKED";
		}
	}
	return "";
}

model::GridPath LevelLoader::BuildPathGrid(const LevelData& InLevel)
{
	return BuildPathGrid(InLevel, GameContext::Get<LevelLegendManager>().Get());
}

model::GridPath LevelLoader::BuildPathGrid(const LevelData& InLevel, const model::LevelLegend& InLegend)
{
	return InLegend.BuildPathGrid(InLevel.Rows, InLevel.Rows.IsEmpty() ? 0 : static_cast<int>(InLevel.Rows.Front().size()));
}

TArray<std::string> LevelLoader::ResolvePool(const SpawnRule& InRule)
{
	const bool bRestricted{ !InRule.Types.IsEmpty() || !InRule.Enemies.IsEmpty() };

	TArray<std::string> Result;
	for (const auto& Enemy : GameContext::Get<EnemyCatalog>().GetAll())
	{
		const bool bIncluded{ !bRestricted || Contains(InRule.Enemies, Enemy.Id) || Contains(InRule.Types, Enemy.Kind) };
		const bool bExcluded{ Contains(InRule.ExcludeEnemies, Enemy.Id) || Contains(InRule.ExcludeTypes, Enemy.Kind) };
		if (bIncluded && !bExcluded)
		{
			Result.PushBack(std::string(Enemy.Id.View()));
		}
	}
	return Result;
}

SpawnRule LevelLoader::GetRule(const LevelData& InLevel, const char InSpawner)
{
	const SpawnRule* const Found = InLevel.Spawners.Find(InSpawner);
	if (Found)
	{
		return *Found;
	}

	// An undescribed spawner sends the enemies listed in the simple form of the level.
	SpawnRule Rule;
	Rule.Enemies = InLevel.EnemyIds;
	return Rule;
}

int LevelLoader::GetTotalEnemies(const LevelData& InLevel)
{
	int Total{ 0 };
	for (const auto& CurrentWave : InLevel.Waves)
	{
		for (const auto& CurrentEntry : CurrentWave.Entries)
		{
			Total += CurrentEntry.Count;
		}
	}
	return Total;
}

bool LevelLoader::HasOwnPools(const LevelData& InLevel)
{
	return !InLevel.Spawners.IsEmpty() || LevelDataLoader::HasAuthoredWaves(InLevel);
}

std::string LevelLoader::ToJson(const LevelData& InLevel)
{
	return LevelDataLoader::WriteLevel(InLevel);
}

} // namespace game
