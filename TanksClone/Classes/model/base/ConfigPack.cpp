#include "model/base/ConfigPack.h"

#include <cstdint>
#include <cstring>
#include <map>

namespace game::model::config_pack
{
namespace
{
	constexpr std::string_view Magic{ "TCPK" };
	constexpr char Version{ 1 };
	constexpr int MaxDepth{ 64 };

	enum class Tag : char
	{
		Null,
		False,
		True,
		Int,
		Double,
		String,
		Array,
		Object
	};

	void WriteNumber(std::string& OutData, std::uint64_t InValue)
	{
		for (; InValue >= 0x80; InValue >>= 7)
		{
			OutData += static_cast<char>((InValue & 0x7F) | 0x80);
		}
		OutData += static_cast<char>(InValue);
	}

	struct Writer
	{
		std::map<std::string, std::uint64_t, std::less<>> Indices;
		TArray<std::string> Strings;
		std::string Body;

		void Text(const std::string_view InText)
		{
			auto Found{ Indices.find(InText) };
			if (Found == Indices.end())
			{
				Found = Indices.emplace(std::string(InText), Strings.Size()).first;
				Strings.PushBack(std::string(InText));
			}
			WriteNumber(Body, Found->second);
		}

		void Put(const Tag InTag) { Body += static_cast<char>(InTag); }

		void Value(const JsonValue& InValue)
		{
			switch (InValue.GetType())
			{
			case JsonValue::Type::Null:
				Put(Tag::Null);
				break;
			case JsonValue::Type::Bool:
				Put(InValue.AsBool() ? Tag::True : Tag::False);
				break;
			case JsonValue::Type::Int:
			{
				// the sign goes into the lowest bit, so small negative numbers stay short
				const std::int64_t Number{ InValue.AsInt() };
				Put(Tag::Int);
				WriteNumber(Body, (static_cast<std::uint64_t>(Number) << 1) ^ static_cast<std::uint64_t>(Number >> 63));
				break;
			}
			case JsonValue::Type::Double:
			{
				const double Number{ InValue.AsDouble() };
				char Bytes[sizeof(Number)];
				std::memcpy(Bytes, &Number, sizeof(Number));
				Put(Tag::Double);
				Body.append(Bytes, sizeof(Bytes));
				break;
			}
			case JsonValue::Type::String:
				Put(Tag::String);
				Text(InValue.AsString());
				break;
			case JsonValue::Type::Array:
				Put(Tag::Array);
				WriteNumber(Body, InValue.GetArray().Size());
				for (const JsonValue& Item : InValue.GetArray())
				{
					Value(Item);
				}
				break;
			case JsonValue::Type::Object:
				Put(Tag::Object);
				WriteNumber(Body, InValue.GetMembers().Size());
				for (const auto& Member : InValue.GetMembers())
				{
					Text(Member.Key.View());
					Value(Member.Value);
				}
				break;
			}
		}
	};

	/** Reads with bounds checks; bFailed stays set after the first bad byte. */
	struct Reader
	{
		std::string_view Data;
		TArray<std::string_view> Strings;
		bool bFailed{ false };

		std::string_view Take(const std::uint64_t InCount)
		{
			if (bFailed || InCount > Data.size())
			{
				bFailed = true;
				return {};
			}
			const std::string_view Result{ Data.substr(0, static_cast<std::size_t>(InCount)) };
			Data.remove_prefix(static_cast<std::size_t>(InCount));
			return Result;
		}

		std::uint64_t Number()
		{
			std::uint64_t Result{ 0 };
			for (int Shift = 0; Shift < 64; Shift += 7)
			{
				const std::string_view Byte{ Take(1) };
				if (bFailed)
				{
					return 0;
				}
				Result |= static_cast<std::uint64_t>(Byte[0] & 0x7F) << Shift;
				if ((Byte[0] & 0x80) == 0)
				{
					return Result;
				}
			}
			bFailed = true;
			return 0;
		}

		/** A count of items of at least one byte each. */
		std::size_t Count()
		{
			const std::uint64_t Result{ Number() };
			bFailed = bFailed || Result > Data.size();
			return bFailed ? 0 : static_cast<std::size_t>(Result);
		}

		std::string_view Text()
		{
			const std::uint64_t Index{ Number() };
			bFailed = bFailed || Index >= Strings.Size();
			return bFailed ? std::string_view() : Strings[static_cast<std::size_t>(Index)];
		}

		JsonValue Value(const int InDepth)
		{
			const std::string_view Byte{ Take(1) };
			if (bFailed || InDepth > MaxDepth)
			{
				bFailed = true;
				return JsonValue();
			}
			switch (static_cast<Tag>(Byte[0]))
			{
			case Tag::Null:
				return JsonValue();
			case Tag::False:
				return JsonValue(false);
			case Tag::True:
				return JsonValue(true);
			case Tag::Int:
			{
				const std::uint64_t Packed{ Number() };
				return JsonValue(static_cast<int>(static_cast<std::int64_t>(Packed >> 1) ^ -static_cast<std::int64_t>(Packed & 1)));
			}
			case Tag::Double:
			{
				const std::string_view Bytes{ Take(sizeof(double)) };
				double Result{ 0.0 };
				if (!bFailed)
				{
					std::memcpy(&Result, Bytes.data(), sizeof(Result));
				}
				return JsonValue(Result);
			}
			case Tag::String:
				return JsonValue(std::string(Text()));
			case Tag::Array:
			{
				JsonValue::Array Items;
				const std::size_t Size{ Count() };
				Items.Reserve(Size);
				for (std::size_t Index = 0; Index < Size && !bFailed; ++Index)
				{
					Items.PushBack(Value(InDepth + 1));
				}
				return JsonValue(std::move(Items));
			}
			case Tag::Object:
			{
				JsonValue::Object Members;
				const std::size_t Size{ Count() };
				for (std::size_t Index = 0; Index < Size && !bFailed; ++Index)
				{
					const std::string_view Key{ Text() };
					Members.InsertOrAssign(Key, Value(InDepth + 1));
				}
				return JsonValue(std::move(Members));
			}
			}
			bFailed = true;
			return JsonValue();
		}
	};
}

std::string Write(const TArray<Entry>& InEntries)
{
	Writer Out;
	WriteNumber(Out.Body, InEntries.Size());
	for (const Entry& Current : InEntries)
	{
		Out.Text(Current.Id);
		Out.Value(Current.Values);
	}
	std::string Result(Magic);
	Result += Version;
	WriteNumber(Result, Out.Strings.Size());
	for (const std::string& Text : Out.Strings)
	{
		WriteNumber(Result, Text.size());
		Result += Text;
	}
	return Result + Out.Body;
}

std::optional<TArray<Entry>> Read(const std::string_view InData)
{
	Reader In{ InData };
	if (In.Take(Magic.size()) != Magic || In.Take(1) != std::string_view(&Version, 1))
	{
		return std::nullopt;
	}
	const std::size_t StringCount{ In.Count() };
	In.Strings.Reserve(StringCount);
	for (std::size_t Index = 0; Index < StringCount && !In.bFailed; ++Index)
	{
		In.Strings.PushBack(In.Take(In.Number()));
	}
	TArray<Entry> Result;
	const std::size_t EntryCount{ In.Count() };
	Result.Reserve(EntryCount);
	for (std::size_t Index = 0; Index < EntryCount && !In.bFailed; ++Index)
	{
		const std::string_view Id{ In.Text() };
		Result.PushBack({ std::string(Id), In.Value(0) });
	}
	if (In.bFailed || !In.Data.empty())
	{
		return std::nullopt;
	}
	return Result;
}
} // namespace game::model::config_pack
