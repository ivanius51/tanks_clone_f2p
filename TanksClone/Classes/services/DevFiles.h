#pragma once

#include <string>
#include <string_view>

/** Saving of the debug editors. */
namespace game::dev_files
{
/**
 * Writes a resource into the source tree (InRoot) and into the copy the running game reads, so that a restart of the
 * same build shows it without a rebuild. False when the source file cannot be written.
 */
bool Write(std::string_view InRoot, std::string_view InPath, std::string_view InText);
} // namespace game::dev_files
