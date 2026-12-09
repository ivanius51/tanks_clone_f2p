#pragma once

#include <string>
#include <string_view>

#include "templates/TContainers.h"

namespace game
{
/**
 * Files a crash archive takes along besides the report and the minidump: the log, the replay being recorded.
 * Engine-free; whoever owns a file names it here and clears it when the file is gone.
 */
class CrashAttachments
{
public:
	struct Entry
	{
		std::string Name;
		std::string Path;
	};

	/** An empty InPath removes the entry. */
	static void Set(std::string_view InName, std::string_view InPath);
	static const TArray<Entry>& GetAll();
};
} // namespace game
