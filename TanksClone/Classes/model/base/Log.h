#pragma once

namespace game::ports
{
class ILogSink;
}

namespace game::model
{

enum class ELogLevel
{
	Info,
	Warning,
	Error
};

/**
 * Engine-free logging for the Model and the code around it. Text goes to the installed sink (console, file, a
 * platform log); with no sink installed it is dropped. The sink is not owned and must outlive its use.
 */
class Log
{
public:
	static void SetSink(ports::ILogSink* InSink);
	/** The installed sink, or null; a sink that wraps another one forwards to it. */
	static ports::ILogSink* GetSink();

	/** Writes out what the sink kept back: lines are buffered until the end of the frame (warnings and errors go out at once). */
	static void Flush();

	static void Write(ELogLevel InLevel, const char* InFormat, ...);

	template <typename... TArgs>
	static void Info(const char* InFormat, TArgs... InArgs) { Write(ELogLevel::Info, InFormat, InArgs...); }

	template <typename... TArgs>
	static void Warn(const char* InFormat, TArgs... InArgs) { Write(ELogLevel::Warning, InFormat, InArgs...); }

	template <typename... TArgs>
	static void Error(const char* InFormat, TArgs... InArgs) { Write(ELogLevel::Error, InFormat, InArgs...); }
};

} // namespace game::model

/**
 * Object, widget and scene lifetime lines ("life + ..." when made, "life - ..." when gone), to find leaks: every + needs its -.
 * Off by default (they flood the log); build with TANKS_LIFE_LOG defined (cmake -DTANKS_LIFE_LOG=ON) to get them.
 */
#ifdef TANKS_LIFE_LOG
#define LIFE_LOG(...) ::game::model::Log::Info(__VA_ARGS__)
#else
#define LIFE_LOG(...) ((void)0)
#endif
