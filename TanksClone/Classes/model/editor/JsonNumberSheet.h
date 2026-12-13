#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "templates/TContainers.h"

namespace game::model
{
/** One number of a JSON text: where it stands and how it is reached from its top-level entry. */
struct JsonNumber
{
	/** Names and 1-based list positions below the entry, e.g. "particles 2 size 1". */
	std::string Path;
	/** The first name of Path when it leads to an object or a list, with the position in a list of objects; empty otherwise. */
	std::string Section;
	/** The nearest key above the number: what the number means. */
	std::string Key;
	std::size_t Begin{ 0 };
	std::size_t Length{ 0 };
	float Value{ 0.0f };
};

/** The numbers of a JSON object of entries, read and rewritten in place so the text stays as it was written. */
namespace json_numbers
{
	TArray<std::string> GetEntries(std::string_view InText);
	TArray<JsonNumber> Find(std::string_view InText, std::string_view InEntry);
	void Replace(std::string& InOutText, const JsonNumber& InNumber, float InValue, bool bInWhole);
}
} // namespace game::model
