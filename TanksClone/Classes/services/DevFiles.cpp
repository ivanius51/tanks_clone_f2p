#include "services/DevFiles.h"

#include <filesystem>
#include <fstream>

#include "core/GameContext.h"
#include "model/editor/EditorLibrary.h"
#include "ports/IFileSource.h"

namespace game::dev_files
{
namespace
{
	bool WriteFile(const std::string& InPath, const std::string_view InText)
	{
		std::ofstream Out(InPath, std::ios::binary | std::ios::trunc);
		Out << InText;
		Out.close();
		return !Out.fail();
	}
}

bool Write(const std::string_view InRoot, const std::string_view InPath, const std::string_view InText)
{
	const std::string Source{ model::JoinSourcePath(InRoot, InPath) };
	if (!WriteFile(Source, InText))
	{
		return false;
	}
	const std::string Running{ GameContext::Get().GetFileSource().Locate(std::string(InPath)) };
	std::error_code Error;
	if (!Running.empty() && !std::filesystem::equivalent(Running, Source, Error))
	{
		WriteFile(Running, InText);
	}
	return true;
}
} // namespace game::dev_files
