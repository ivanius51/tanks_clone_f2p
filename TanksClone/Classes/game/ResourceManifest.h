#pragma once

#include <map>
#include <string>

#include "services/ResourceSet.h"
#include "templates/TContainers.h"

namespace game
{
struct LevelData;
}

namespace game
{
/**
 * Says which sprite atlases are needed, from configs/resources.json and the configs of the enemies:
 * the atlases the whole game uses, and the atlases of one level (its tileset and the enemies its waves can send).
 */
class ResourceManifest
{
public:
	ResourceManifest();

	const TArray<std::string>& GetGlobalAtlases() const;
	std::string GetTilesetName(const std::string& InTileset) const;
	std::string GetTilesetAtlas(const std::string& InTileset) const;
	static std::string GetTilesetFrame(const std::string& InTileset, const std::string& InFrame);

	TArray<std::string> GetTilesetAtlases() const;
	TArray<std::string> GetTilesetNames() const;

	// TArray<std::string> GetLevelAtlases(const LevelData& InLevel) const;
	const TArray<std::string>& GetLevelAtlases(const LevelData& InLevel) const;

	TArray<std::string> GetLevelSounds(const LevelData& InLevel) const;

	// TArray<std::string> GetEnemyAtlases() const;
	const TArray<std::string>& GetEnemyAtlases() const;

	// TArray<std::string> GetLevelSounds(const LevelData& InLevel) const;
	// const TArray<std::string>& GetLevelSounds(const LevelData& InLevel) const;
	ResourceSet GetLevelResources(const LevelData& InLevel, bool bInWithSounds) const;

private:
	TArray<std::string> GlobalAtlases;
	TMap<FPersistentString, FPersistentString> Tilesets;
	FPersistentString DefaultTileset;

	// Stored cached atlases
	mutable TArray<std::string> EnemyAtlases;
	mutable TArray<std::string> LevelAtlases;
	mutable TArray<std::string> LevelSounds;
	mutable TMap<FPersistentString, TArray<std::string>> LevelAtlasesCache;
	mutable TMap<FPersistentString, TArray<std::string>> LevelSoundsCache;
};
} // namespace game
