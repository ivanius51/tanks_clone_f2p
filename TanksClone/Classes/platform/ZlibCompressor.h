#pragma once

#include "ports/ICompressor.h"

namespace game::platform
{
/** zlib (deflate) with the unpacked size in front. */
class ZlibCompressor : public ports::ICompressor
{
public:
	std::optional<std::string> Compress(std::string_view InData) const override;
	std::optional<std::string> Decompress(std::string_view InData) const override;
};
} // namespace game::platform
