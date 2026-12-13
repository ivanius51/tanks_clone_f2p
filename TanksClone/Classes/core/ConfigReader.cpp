#include "core/ConfigReader.h"

#include <algorithm>
#include <chrono>

#include "core/JsonConfigNode.h"
#include "ports/IFileSource.h"
#include "model/base/ConfigPack.h"
#include "platform/ZlibCompressor.h"
#include "model/base/JsonValue.h"
#include "model/base/Log.h"
#include "templates/TContainers.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"

namespace game
{

namespace
{

	ObjectConfig ParseConfig(const std::string& InJsonText, const std::string& InId)
	{
		ObjectConfig Result;
		bool bIsValidJson{ false };
		Result.Values = model::JsonValue::Parse(InJsonText, &bIsValidJson);
		if (!bIsValidJson || !Result.Values.IsObject())
		{
			model::Log::Error("ConfigReader: failed to parse %s", InId.c_str());
			return Result;
		}

		Result.Node = MakeHandle<JsonConfigNode>(Result.Values, InId);
		return Result;
	}

	bool EndsWith(std::string_view InText, std::string_view InSuffix)
	{
		return InText.size() >= InSuffix.size() && InText.compare(InText.size() - InSuffix.size(), InSuffix.size(), InSuffix) == 0;
	}

} // namespace

const ObjectConfig& ConfigReader::GetObjectData(const std::string_view InId) const
{
	static const ObjectConfig EMPTY;

	const ObjectConfig* const Found = ConfigsData.Find(InId);
	if (!Found)
	{
		model::Log::Warn("ConfigReader: config not found, id - %.*s", static_cast<int>(InId.size()), InId.data());
		return EMPTY;
	}
	return *Found;
}

const model::IConfigNode& ConfigReader::GetConfig(const std::string_view InId) const
{
	static const JsonConfigNode Empty(model::JsonValue(), "<missing>");
	const ObjectConfig& Config{ GetObjectData(InId) };
	return Config.Node ? *Config.Node : Empty;
}

const model::IConfigNode& ConfigReader::GetResourcesConfig()
{
	return GameContext::Get<ConfigReader>().GetConfig(ResourcesConfig);
}

const model::IConfigNode& ConfigReader::GetLoadingConfig()
{
	return GameContext::Get<ConfigReader>().GetConfig(LoadingConfig);
}

bool ConfigReader::HasConfig(const std::string_view InId) const
{
	return ConfigsData.Find(InId) != nullptr;
}

TArray<FPersistentString> ConfigReader::GetConfigIds(const std::string_view InPrefix) const
{
	TArray<FPersistentString> Ids;
	for (const auto& Config : ConfigsData)
	{
		if (Config.Key.View().compare(0, InPrefix.size(), InPrefix) != 0)
		{
			continue;
		}
		Ids.PushBack(Config.Key);
	}
	return Ids;
}

bool ConfigReader::LoadConfigFile(const std::string& InFullPath, const std::string& InId)
{
	const std::optional<std::string> Text{ GameContext::Get().GetFileSource().Read(InFullPath) };
	return Text && LoadConfigText(*Text, InId);
}

bool ConfigReader::LoadConfigText(const std::string& InText, const std::string& InId)
{
	ObjectConfig Config{ ParseConfig(InText, InId) };
	if (Config.Values.GetMembers().IsEmpty())
	{
		return false;
	}
	const FPersistentString Id{ InId };
	ConfigsData.InsertOrAssign(Id, std::move(Config));
	MergeParts(Id, 0);
	return true;
}

void ConfigReader::SetNameResolver(NameResolver InResolver)
{
	Resolver = std::move(InResolver);
	MergeAllParts();
}

void ConfigReader::MergeAllParts()
{
	TArray<FPersistentString> Ids;
	for (const auto& Config : ConfigsData)
	{
		Ids.PushBack(Config.Key);
	}
	for (const FPersistentString Id : Ids)
	{
		MergeParts(Id, 0);
	}
}

void ConfigReader::MergeParts(const FPersistentString InId, const int InDepth)
{
	constexpr int MaxDepth{ 4 };
	ObjectConfig* const Config = ConfigsData.Find(InId.View());
	if (!Resolver || !Config || !Config->Values.IsObject() || InDepth > MaxDepth)
	{
		return;
	}
	model::JsonValue::Object Members{ Config->Values.GetMembers() };
	bool bChanged{ false };
	for (const char* const PartKey : { "look", "balance", "extends" })
	{
		const model::JsonValue* const Part = Members.Find(PartKey);
		if (!Part || !Part->IsString())
		{
			continue;
		}
		const FPersistentString PartPath{ Resolver(Part->AsString()) };
		if (PartPath.IsEmpty() || PartPath == InId)
		{
			continue;
		}
		MergeParts(PartPath, InDepth + 1);
		const ObjectConfig* const PartConfig = ConfigsData.Find(PartPath.View());
		if (!PartConfig || !PartConfig->Values.IsObject())
		{
			continue;
		}
		for (const auto& Entry : PartConfig->Values.GetMembers())
		{
			if (!Members.Find(Entry.Key.View()))
			{
				Members.InsertOrAssign(Entry.Key, Entry.Value);
				bChanged = true;
			}
		}
	}
	if (bChanged)
	{
		Config->Values = model::JsonValue(std::move(Members));
		Config->Node = MakeHandle<JsonConfigNode>(Config->Values, std::string(InId.View()));
	}
}

void ConfigReader::ReadObjectConfigs(const std::string& InFolderPath)
{
	const ports::IFileSource& Files{ GameContext::Get().GetFileSource() };
	const std::size_t Before{ ConfigsData.Size() };
	const auto Start{ std::chrono::steady_clock::now() };

	for (const std::string& Path : Files.List(InFolderPath))
	{
		if (!EndsWith(Path, ".json") || ConfigsData.Find(Path))
		{
			continue;
		}
		ConfigsData.InsertOrAssign(FPersistentString{ Path }, ParseConfig(Files.Read(Path).value_or(std::string()), Path));
	}
	ReadPack(InFolderPath);
	if (ConfigsData.Size() != Before)
	{
		MergeAllParts();
		model::Log::Info("ConfigReader: %d configs in %d ms", static_cast<int>(ConfigsData.Size() - Before),
			static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - Start).count()));
	}
}

void ConfigReader::ReadPack(const std::string& InFolderPath)
{
	const std::string PackName{ InFolderPath.substr(0, InFolderPath.find_last_not_of('/') + 1) + ".pak" };
	const std::optional<std::string> Bytes{ GameContext::Get().GetFileSource().Read(PackName) };
	if (!Bytes)
	{
		return;
	}
	const std::optional<std::string> Unpacked{ platform::ZlibCompressor().Decompress(*Bytes) };
	std::optional<TArray<model::config_pack::Entry>> Entries = Unpacked ? model::config_pack::Read(*Unpacked) : std::nullopt;
	if (!Entries)
	{
		model::Log::Error("ConfigReader: damaged pack %s", PackName.c_str());
		return;
	}
	for (model::config_pack::Entry& Current : *Entries)
	{
		if (Current.Id.compare(0, InFolderPath.size(), InFolderPath) != 0 || ConfigsData.Find(Current.Id))
		{
			continue;
		}
		ObjectConfig Config;
		Config.Values = std::move(Current.Values);
		Config.Node = MakeHandle<JsonConfigNode>(Config.Values, Current.Id);
		ConfigsData.InsertOrAssign(FPersistentString{ Current.Id }, std::move(Config));
	}
}

} // namespace game
