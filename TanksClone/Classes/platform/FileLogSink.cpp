#include "platform/FileLogSink.h"

#include <cstdio>

#ifdef _WIN32
#include <windows.h>
#endif

namespace game
{

namespace
{
	bool GEchoToConsole{ true };

	const char* LevelPrefix(const model::ELogLevel InLevel)
	{
		switch (InLevel)
		{
		case model::ELogLevel::Warning:
			return "[warning] ";
		case model::ELogLevel::Error:
			return "[error] ";
		default:
			return "";
		}
	}
} // namespace

FileLogSink::FileLogSink(const std::string& InFilePath)
	: File(InFilePath, std::ios::out | std::ios::trunc)
{
}

void FileLogSink::Write(const model::ELogLevel InLevel, const std::string_view InText)
{
	const std::string Line{ std::string(LevelPrefix(InLevel)) + std::string(InText) + "\n" };
	if (GEchoToConsole)
	{
		std::fputs(Line.c_str(), stdout);
	}
#ifdef _WIN32
	OutputDebugStringA(Line.c_str());
#endif
	if (File.is_open())
	{
		File << Line;
	}
	// Info waits for the end of the frame; what is wrong must survive a crash right away.
	if (InLevel != model::ELogLevel::Info)
	{
		Flush();
	}
}

void FileLogSink::SetEchoToConsole(const bool bInEcho)
{
	GEchoToConsole = bInEcho;
}

void FileLogSink::Flush()
{
	std::fflush(stdout);
	if (File.is_open())
	{
		File.flush();
	}
}

} // namespace game
