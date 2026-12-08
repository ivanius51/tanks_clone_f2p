#pragma once

#include <filesystem>

namespace game
{
/**
 * The build step of a shipping copy (tools\make_dist.ps1): writes every config of InResources/configs into
 * InResources/configs.pak, binary and zlib compressed. The localization texts stay JSON. Deletes nothing.
 * False when a config does not parse or the pack cannot be written.
 */
bool PackConfigs(const std::filesystem::path& InResources);
} // namespace game
