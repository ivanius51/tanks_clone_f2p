#include "services/ConfigPacker.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

#include "model/base/ConfigPack.h"
#include "model/base/Log.h"
#include "platform/ZlibCompressor.h"

namespace game
{
bool PackConfigs(const std::filesystem::path& InResources)
{
	std::error_code Error;
	TArray<std::filesystem::path> Files;
	for (std::filesystem::recursive_directory_iterator It(InResources / "configs", Error), End; !Error && It != End; It.increment(Error))
	{
		if (It->path().extension() == ".json" && It->path().parent_path().filename() != "strings")
		{
			Files.PushBack(It->path());
		}
	}
	if (Error || Files.IsEmpty())
	{
		model::Log::Error("ConfigPacker: no configs to pack");
		return false;
	}
	std::sort(Files.begin(), Files.end());

	TArray<model::config_pack::Entry> Entries;
	for (const std::filesystem::path& File : Files)
	{
		std::ifstream In(File, std::ios::binary);
		const std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		const std::string Id{ File.lexically_relative(InResources).generic_string() };
		bool bParsed{ false };
		model::JsonValue Values{ model::JsonValue::Parse(Text, &bParsed) };
		if (!bParsed || !Values.IsObject())
		{
			model::Log::Error("ConfigPacker: failed to parse %s", Id.c_str());
			return false;
		}
		Entries.PushBack({ Id, std::move(Values) });
	}

	const std::optional<std::string> Packed{ platform::ZlibCompressor().Compress(model::config_pack::Write(Entries)) };
	if (!Packed)
	{
		return false;
	}
	std::ofstream Out(InResources / "configs.pak", std::ios::binary | std::ios::trunc);
	Out << *Packed;
	Out.close();
	return !Out.fail();
}
} // namespace game
