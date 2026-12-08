#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "model/base/JsonValue.h"
#include "templates/TContainers.h"

namespace game::model::config_pack
{
struct Entry
{
	std::string Id;
	JsonValue Values;
};

/**
 * Many configs as one binary block: every key and text once in a table, the values as tagged numbers pointing into it.
 * Compression is the caller's (ports::ICompressor).
 */
std::string Write(const TArray<Entry>& InEntries);
/** Nothing for damaged data or another version of the format. */
std::optional<TArray<Entry>> Read(std::string_view InData);
} // namespace game::model::config_pack
