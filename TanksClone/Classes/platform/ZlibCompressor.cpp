#include "platform/ZlibCompressor.h"

#include <cstdint>

#if defined(_WIN32)
#include <win32-specific/zlib/include/zlib.h>
#else
#include <zlib/include/zlib.h>
#endif

namespace game::platform
{

namespace
{
	constexpr std::size_t SizeBytes{ 4 };
	constexpr std::uint32_t MaxUnpackedSize{ 256u * 1024u * 1024u };
}

std::optional<std::string> ZlibCompressor::Compress(const std::string_view InData) const
{
	if (InData.size() > MaxUnpackedSize)
	{
		return std::nullopt;
	}
	uLongf PackedSize{ compressBound(static_cast<uLong>(InData.size())) };
	std::string Result(SizeBytes + PackedSize, '\0');
	for (std::size_t Index = 0; Index < SizeBytes; ++Index)
	{
		Result[Index] = static_cast<char>(InData.size() >> (Index * 8));
	}
	const int Status{ compress2(reinterpret_cast<Bytef*>(Result.data() + SizeBytes), &PackedSize,
		reinterpret_cast<const Bytef*>(InData.data()), static_cast<uLong>(InData.size()), Z_BEST_COMPRESSION) };
	if (Status != Z_OK)
	{
		return std::nullopt;
	}
	Result.resize(SizeBytes + PackedSize);
	return Result;
}

std::optional<std::string> ZlibCompressor::Decompress(const std::string_view InData) const
{
	if (InData.size() < SizeBytes)
	{
		return std::nullopt;
	}
	std::uint32_t Size{ 0 };
	for (std::size_t Index = 0; Index < SizeBytes; ++Index)
	{
		Size |= static_cast<std::uint32_t>(static_cast<unsigned char>(InData[Index])) << (Index * 8);
	}
	if (Size > MaxUnpackedSize)
	{
		return std::nullopt;
	}
	std::string Result(Size, '\0');
	uLongf UnpackedSize{ Size };
	const int Status{ uncompress(reinterpret_cast<Bytef*>(Result.data()), &UnpackedSize,
		reinterpret_cast<const Bytef*>(InData.data() + SizeBytes), static_cast<uLong>(InData.size() - SizeBytes)) };
	if (Status != Z_OK || UnpackedSize != Size)
	{
		return std::nullopt;
	}
	return Result;
}

} // namespace game::platform
