#pragma once

#include <optional>
#include <string>

#include "templates/TContainers.h"

namespace game::ports
{
/**
 * Port: reads the files that ship with the game. A path is relative to the resources, e.g. "configs/strings/english.json";
 * where they are (folders, search paths, an archive, a download) is the adapter's business.
 */
class IFileSource
{
public:
	virtual ~IFileSource() = default;

	virtual bool Exists(const std::string& InPath) const = 0;
	/** The file's bytes, text or binary; nothing when there is no such file. */
	virtual std::optional<std::string> Read(const std::string& InPath) const = 0;
	/** Where the file is on disk, for tools that write it back; empty when it is not a plain file. */
	virtual std::string Locate(const std::string& InPath) const = 0;
	/** Every file below InFolder ("configs/"), each once, as paths that start with InFolder. */
	virtual TArray<std::string> List(const std::string& InFolder) const = 0;
};
} // namespace game::ports
