#include "game/ResourceManifest.h"

#include <algorithm>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/level/EnemyCatalog.h"
#include "game/objects/TankLoader.h"
#include "model/base/ConfigNode.h"
#include "services/ResourceManager.h"
#include "templates/TContainers.h"
#include "game/level/LevelLoader.h"

namespace game
{

namespace
{
	void AddUnique(TArray<std::string>& InList, const std::string& InItem)
	{
		if (!InItem.empty() && std::find(InList.begin(), InList.end(), InItem) == InList.end())
		{
			InList.PushBack(InItem);
		}
	}

	void AddSound(TArray<std::string>& InList, const model::ResourceId& InSound)
	{
		if (InSound.IsValid())
		{
			AddUnique(InList, std::string(InSound.GetName()));
		}
	}

	void AddTankSounds(TArray<std::string>& InList, const TankDef& InDef)
	{
		AddSound(InList, InDef.HitSound);
		AddSound(InList, InDef.ArmorSound);
		AddSound(InList, InDef.ExplodeSound);
		for (const WeaponDef& CurrentWeapon : InDef.Weapons)
		{
			AddSound(InList, CurrentWeapon.FireSound);
		}
		for (const model::AbilityDef& CurrentAbility : InDef.Abilities)
		{
			AddSound(InList, CurrentAbility.ActivateSound);
		}
	}

	// Summoned and split-off enemies are not in the wave pools but still need their atlas.
	constexpr int MaxSpawnDepth{ 3 };

	void AddEnemyAtlases(TArray<std::string>& InList, const EnemyDef& InEnemy, const int InDepth)
	{
		AddUnique(InList, std::string(InEnemy.Atlas.View()));
		if (InDepth >= MaxSpawnDepth)
		{
			return;
		}
		const TankDef Def{ TankLoader::ReadTank(GameContext::Get<ConfigReader>().GetConfig(InEnemy.ConfigId)) };
		TArray<FPersistentString> Spawned;
		Spawned.PushBack(Def.SplitInto);
		for (const TankPhaseDef& CurrentPhase : Def.Phases)
		{
			Spawned.PushBack(CurrentPhase.SummonConfig);
		}
		for (const FPersistentString& CurrentConfig : Spawned)
		{
			if (CurrentConfig.View().empty())
			{
				continue;
			}
			for (const EnemyDef& Candidate : GameContext::Get<EnemyCatalog>().GetAll())
			{
				if (Candidate.ConfigId == CurrentConfig)
				{
					AddEnemyAtlases(InList, Candidate, InDepth + 1);
				}
			}
		}
	}

	// A field is either the value itself or the path of a config that holds it under the same key.
	const model::IConfigNode* FindField(const model::IConfigNode& InConfig, const std::string& InKey)
	{
		const model::IConfigNode* const Field = InConfig.FindChild(InKey);
		if (!Field)
		{
			return nullptr;
		}
		std::string ReferencedConfig;
		if (!Field->ReadSelf(ReferencedConfig))
		{
			return Field;
		}
		return GameContext::Get<ConfigReader>().GetConfig(ReferencedConfig).FindChild(InKey);
	}
}

ResourceManifest::ResourceManifest()
{
	const model::IConfigNode& ConfigData{ ConfigReader::GetResourcesConfig() };

	const model::IConfigNode* const Global = FindField(ConfigData, "global_atlases");
	if (Global)
	{
		for (std::size_t Index = 0; Index < Global->GetItemCount(); ++Index)
		{
			std::string CurrentAtlas;
			if (Global->GetItem(Index)->ReadSelf(CurrentAtlas))
			{
				AddUnique(GlobalAtlases, CurrentAtlas);
			}
		}
	}

	const model::IConfigNode* const TilesetList = FindField(ConfigData, "tilesets");
	if (TilesetList)
	{
		for (const std::string& Key : TilesetList->GetKeys())
		{
			FPersistentString Value;
			if (TilesetList->TryRead(Key, Value))
			{
				Tilesets[FPersistentString(Key)] = std::move(Value);
			}
		}
	}
	std::string DefaultName;
	if (const model::IConfigNode* const Default = FindField(ConfigData, "default_tileset"))
	{
		Default->ReadSelf(DefaultName);
	}
	DefaultTileset = FPersistentString(DefaultName);
}

const TArray<std::string>& ResourceManifest::GetGlobalAtlases() const
{
	return GlobalAtlases;
}

std::string ResourceManifest::GetTilesetName(const std::string& InTileset) const
{
	return Tilesets.Find(FPersistentString(InTileset)) ? InTileset : DefaultTileset.ToString();
}

std::string ResourceManifest::GetTilesetAtlas(const std::string& InTileset) const
{
	const FPersistentString* const Atlas = Tilesets.Find(GetTilesetName(InTileset));
	return Atlas ? Atlas->ToString() : std::string();
}

std::string ResourceManifest::GetTilesetFrame(const std::string& InTileset, const std::string& InFrame)
{
	return InTileset + "/" + InFrame;
}

TArray<std::string> ResourceManifest::GetTilesetNames() const
{
	TArray<std::string> Result;
	for (const auto& CurrentTileset : Tilesets)
	{
		Result.PushBack(CurrentTileset.Key.ToString());
	}
	return Result;
}

TArray<std::string> ResourceManifest::GetTilesetAtlases() const
{
	TArray<std::string> Result;
	for (const auto& CurrentTileset : Tilesets)
	{
		AddUnique(Result, CurrentTileset.Value.ToString());
	}
	return Result;
}

const TArray<std::string>& ResourceManifest::GetLevelAtlases(const LevelData& InLevel) const
{
	FPersistentString LevelName(InLevel.Name);
	if (const TArray<std::string>* const Cached = LevelAtlasesCache.Find(LevelName))
	{
		return *Cached;
	}

	TArray<std::string> Result;
	AddUnique(Result, GetTilesetAtlas(InLevel.Tileset));

	for (const auto& CurrentWave : InLevel.Waves)
	{
		for (const auto& CurrentEntry : CurrentWave.Entries)
		{
			for (const auto& CurrentId : LevelLoader::ResolvePool(LevelLoader::GetRule(InLevel, CurrentEntry.Spawner)))
			{
				if (const EnemyDef* Enemy = GameContext::Get<EnemyCatalog>().Find(CurrentId))
				{
					AddEnemyAtlases(Result, *Enemy, 0);
				}
			}
		}
	}
	LevelAtlasesCache[LevelName] = std::move(Result);
	return LevelAtlasesCache[LevelName];
}

TArray<std::string> ResourceManifest::GetLevelSounds(const LevelData& InLevel) const
{
	const ConfigReader& Reader{ GameContext::Get<ConfigReader>() };
	TArray<std::string> Result;
	const FPersistentString PlayerConfig{ GameContext::Get<ResourceManager>().ResolvePath(ids::configs::PlayerTank, model::ResourceKind::Config) };
	AddTankSounds(Result, TankLoader::ReadTank(Reader.GetConfig(PlayerConfig)));

	for (const auto& CurrentWave : InLevel.Waves)
	{
		for (const auto& CurrentEntry : CurrentWave.Entries)
		{
			for (const auto& CurrentId : LevelLoader::ResolvePool(LevelLoader::GetRule(InLevel, CurrentEntry.Spawner)))
			{
				if (const EnemyDef* Enemy = GameContext::Get<EnemyCatalog>().Find(CurrentId))
				{
					AddTankSounds(Result, TankLoader::ReadTank(Reader.GetConfig(Enemy->ConfigId)));
				}
			}
		}
	}
	return Result;
}

ResourceSet ResourceManifest::GetLevelResources(const LevelData& InLevel, const bool bInWithSounds) const
{
	ResourceSet Result;
	Result.Atlases = GetLevelAtlases(InLevel);
	if (bInWithSounds)
	{
		Result.Sounds = GetLevelSounds(InLevel);
	}
	return Result;
}

const TArray<std::string>& ResourceManifest::GetEnemyAtlases() const
{
	if (!EnemyAtlases.IsEmpty())
	{
		return EnemyAtlases;
	}
	for (const auto& Enemy : GameContext::Get<EnemyCatalog>().GetAll())
	{
		AddUnique(EnemyAtlases, Enemy.Atlas.ToString());
	}
	return EnemyAtlases;
}

} // namespace game
