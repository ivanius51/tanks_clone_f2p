#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace game::ports
{
/** Port: packs bytes to save space. Binary data travels in std::string. */
class ICompressor
{
public:
	virtual ~ICompressor() = default;

	virtual std::optional<std::string> Compress(std::string_view InData) const = 0;
	/** Nothing for damaged data. */
	virtual std::optional<std::string> Decompress(std::string_view InData) const = 0;
};
} // namespace game::ports
