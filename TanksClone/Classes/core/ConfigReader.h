#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "core/ObjectTypes.h"
#include "templates/TStoredString.h"
#include "templates/TContainers.h"

namespace game
{
/**
 * Loads every .json file of a resources folder into memory.
 * A config is addressed by its path relative to the resources root,
 * e.g. "configs/strings/english.json".
 */
class ConfigReader
{
public:
	ConfigReader() = default;
	~ConfigReader() = default;
	ConfigReader(const ConfigReader&) = delete;
	ConfigReader& operator=(const ConfigReader&) = delete;

	const ObjectConfig& GetObjectData(std::string_view InId) const;
	const ObjectConfig& GetObjectData(const FPersistentString InId) const { return GetObjectData(InId.View()); }

	const model::IConfigNode& GetConfig(std::string_view InId) const;
	const model::IConfigNode& GetConfig(const FPersistentString InId) const { return GetConfig(InId.View()); }
	static const model::IConfigNode& GetResourcesConfig();
	/** Time budgets of the loader and the game tick (configs/platform/loading.json). */
	static const model::IConfigNode& GetLoadingConfig();

	bool HasConfig(std::string_view InId) const;
	bool HasConfig(const FPersistentString InId) const { return HasConfig(InId.View()); }
	TArray<FPersistentString> GetConfigIds(std::string_view InPrefix) const;

	bool LoadConfigFile(const std::string& InFullPath, const std::string& InId);

	bool LoadConfigText(const std::string& InText, const std::string& InId);

	/** Reads the loose .json files of the folder, then whatever else the folder's pack holds (configs.pak of a shipping copy). */
	void ReadObjectConfigs(const std::string& InFolderPath);

	/** Turns a config name ("cfg.x") into its path; set once the resource table can be read. */
	using NameResolver = std::function<FPersistentString(std::string_view)>;
	/**
	 * From now on every loaded config gets its "look", "balance" and "extends" parts merged in
	 * (its own keys win), so every reader sees one object. Merges what is loaded already.
	 */
	void SetNameResolver(NameResolver InResolver);

private:
	void ReadPack(const std::string& InFolderPath);
	void MergeAllParts();
	void MergeParts(FPersistentString InId, int InDepth);

	NameResolver Resolver;

	TMap<FPersistentString, ObjectConfig> ConfigsData;
};
} // namespace game
