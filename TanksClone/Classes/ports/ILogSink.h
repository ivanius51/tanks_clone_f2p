#pragma once

#include <string_view>

#include "model/base/Log.h"

namespace game::ports
{
/**
 * Port: takes finished log lines from model::Log. Where they go (console, debugger, a file next to the crash
 * reports, the browser console) is the adapter's business.
 */
class ILogSink
{
public:
	virtual ~ILogSink() = default;

	virtual void Write(model::ELogLevel InLevel, std::string_view InText) = 0;
	/** Pushes what the sink holds back to its destination; called at the end of a frame and before a crash report. */
	virtual void Flush() {}
};
} // namespace game::ports
