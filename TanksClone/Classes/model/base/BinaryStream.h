#pragma once

#include <bit>
#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
#include <string_view>

#include "model/base/JsonValue.h"

namespace game::model
{
/** Writes little-endian binary data to any std::ostream (a file, memory, an archive entry). */
class BinaryWriter
{
public:
	explicit BinaryWriter(std::ostream& InStream)
		: Stream(InStream)
	{
	}

	void WriteU8(const std::uint8_t InValue) { Stream.put(static_cast<char>(InValue)); }

	// Seven bits per byte, so small numbers (tick deltas, counts) take one byte.
	void WriteVarUint(std::uint64_t InValue)
	{
		while (InValue >= 0x80)
		{
			WriteU8(static_cast<std::uint8_t>(InValue | 0x80));
			InValue >>= 7;
		}
		WriteU8(static_cast<std::uint8_t>(InValue));
	}

	void WriteU32(const std::uint32_t InValue) { WriteFixed(InValue, 4); }
	void WriteU64(const std::uint64_t InValue) { WriteFixed(InValue, 8); }
	void WriteFloat(const float InValue) { WriteU32(std::bit_cast<std::uint32_t>(InValue)); }

	void WriteString(const std::string_view InText)
	{
		WriteVarUint(InText.size());
		Stream.write(InText.data(), static_cast<std::streamsize>(InText.size()));
	}

	void WriteJson(const JsonValue& InValue) { WriteString(InValue.ToString()); }

	bool IsOk() const { return Stream.good(); }

private:
	void WriteFixed(const std::uint64_t InValue, const int InBytes)
	{
		for (int Index = 0; Index < InBytes; ++Index)
		{
			WriteU8(static_cast<std::uint8_t>(InValue >> (Index * 8)));
		}
	}

	std::ostream& Stream;
};

/** Reads what BinaryWriter wrote. Damaged or short data sets IsOk() to false and every later read returns zero. */
class BinaryReader
{
public:
	static constexpr std::uint64_t MaxStringSize = 64u * 1024u * 1024u;

	explicit BinaryReader(std::istream& InStream)
		: Stream(InStream)
	{
	}

	std::uint8_t ReadU8()
	{
		const int Value{ bOk ? Stream.get() : -1 };
		bOk = bOk && Value >= 0;
		return bOk ? static_cast<std::uint8_t>(Value) : 0;
	}

	std::uint64_t ReadVarUint()
	{
		std::uint64_t Result{ 0 };
		for (int Shift = 0; Shift < 64; Shift += 7)
		{
			const std::uint8_t Byte{ ReadU8() };
			Result |= static_cast<std::uint64_t>(Byte & 0x7F) << Shift;
			if ((Byte & 0x80) == 0)
			{
				return bOk ? Result : 0;
			}
		}
		bOk = false;
		return 0;
	}

	std::uint32_t ReadU32() { return static_cast<std::uint32_t>(ReadFixed(4)); }
	std::uint64_t ReadU64() { return ReadFixed(8); }
	float ReadFloat() { return std::bit_cast<float>(ReadU32()); }

	std::string ReadString()
	{
		const std::uint64_t Size{ ReadVarUint() };
		if (!bOk || Size > MaxStringSize)
		{
			bOk = false;
			return {};
		}
		std::string Result(static_cast<std::size_t>(Size), '\0');
		Stream.read(Result.data(), static_cast<std::streamsize>(Size));
		bOk = static_cast<std::uint64_t>(Stream.gcount()) == Size;
		return bOk ? Result : std::string();
	}

	JsonValue ReadJson()
	{
		const std::string Text{ ReadString() };
		bool bParsed{ false };
		JsonValue Result{ JsonValue::Parse(Text, &bParsed) };
		bOk = bOk && bParsed;
		return Result;
	}

	bool IsOk() const { return bOk; }

private:
	std::uint64_t ReadFixed(const int InBytes)
	{
		std::uint64_t Result{ 0 };
		for (int Index = 0; Index < InBytes; ++Index)
		{
			Result |= static_cast<std::uint64_t>(ReadU8()) << (Index * 8);
		}
		return bOk ? Result : 0;
	}

	std::istream& Stream;
	bool bOk{ true };
};
} // namespace game::model
