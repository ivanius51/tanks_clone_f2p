#pragma once

#include <string>
#include <string_view>

namespace game::model::json_text
{
/**
 * Applies the changes made between two JSON texts onto a hand written one, so that its layout and key order stay:
 * what did not change is copied as written, only changed, added and removed values are rewritten.
 * InBefore and InAfter are the writer's own forms of the file before and after editing; InAfter is returned
 * when one of the three texts cannot be parsed.
 */
std::string Merge(std::string_view InOriginal, std::string_view InBefore, std::string_view InAfter);
} // namespace game::model::json_text
