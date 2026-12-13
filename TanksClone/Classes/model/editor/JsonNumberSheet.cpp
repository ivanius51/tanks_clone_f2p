#include "model/editor/JsonNumberSheet.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace game::model::json_numbers
{
namespace
{
	constexpr std::string_view NumberChars{ "+-.eE0123456789" };

	/** Walks a well formed JSON text, collecting the numbers below the entry asked for. */
	struct Walker
	{
		std::string_view Text;
		std::size_t At{ 0 };
		TArray<std::string> Names;

		void SkipSpace()
		{
			while (At < Text.size() && std::string_view(" \t\r\n,:").find(Text[At]) != std::string_view::npos)
			{
				++At;
			}
		}

		std::string ReadString()
		{
			const std::size_t Begin{ ++At };
			while (At < Text.size() && Text[At] != '"')
			{
				At += Text[At] == '\\' ? 2 : 1;
			}
			const std::string Result(Text.substr(Begin, At - Begin));
			++At;
			return Result;
		}

		void ReadValue(TArray<JsonNumber>* const OutNumbers, const bool bInListItem)
		{
			SkipSpace();
			if (At >= Text.size())
			{
				return;
			}
			const char First{ Text[At] };
			if (First == '{' || First == '[')
			{
				const bool bObject{ First == '{' };
				++At;
				int Index{ 0 };
				for (SkipSpace(); At < Text.size() && Text[At] != '}' && Text[At] != ']'; SkipSpace())
				{
					Names.PushBack(bObject ? ReadString() : std::to_string(++Index));
					ReadValue(OutNumbers, !bObject);
					Names.PopBack();
				}
				++At;
			}
			else if (First == '"')
			{
				ReadString();
			}
			else
			{
				const std::size_t Begin{ At };
				while (At < Text.size() && std::string_view(" \t\r\n,]}").find(Text[At]) == std::string_view::npos)
				{
					++At;
				}
				const std::string_view Word{ Text.substr(Begin, At - Begin) };
				if (OutNumbers && !Names.IsEmpty() && Word.find_first_not_of(NumberChars) == std::string_view::npos)
				{
					Add(*OutNumbers, Begin, Word);
				}
			}
		}

		void Add(TArray<JsonNumber>& OutNumbers, const std::size_t InBegin, const std::string_view InWord) const
		{
			JsonNumber Number;
			Number.Begin = InBegin;
			Number.Length = InWord.size();
			Number.Value = std::strtof(std::string(InWord).c_str(), nullptr);
			// the entry itself is Names[0]
			std::size_t From{ 1 };
			if (Names.Size() > 3 && Names[2].find_first_not_of("0123456789") == std::string::npos && Names[1] != "color")
			{
				Number.Section = Names[1] + " " + Names[2];
				From = 3;
			}
			else if (Names.Size() > 2 && Names[2].find_first_not_of("0123456789") != std::string::npos)
			{
				Number.Section = Names[1];
				From = 2;
			}
			for (std::size_t Index = From; Index < Names.Size(); ++Index)
			{
				Number.Path += (Number.Path.empty() ? "" : " ") + Names[Index];
				if (Names[Index].find_first_not_of("0123456789") != std::string::npos)
				{
					Number.Key = Names[Index];
				}
			}
			OutNumbers.PushBack(Number);
		}
	};
}

TArray<std::string> GetEntries(const std::string_view InText)
{
	TArray<std::string> Result;
	Walker Reader{ InText };
	Reader.SkipSpace();
	++Reader.At;
	for (Reader.SkipSpace(); Reader.At < InText.size() && InText[Reader.At] == '"'; Reader.SkipSpace())
	{
		Result.PushBack(Reader.ReadString());
		Reader.ReadValue(nullptr, false);
	}
	return Result;
}

TArray<JsonNumber> Find(const std::string_view InText, const std::string_view InEntry)
{
	TArray<JsonNumber> Result;
	Walker Reader{ InText };
	Reader.SkipSpace();
	++Reader.At;
	for (Reader.SkipSpace(); Reader.At < InText.size() && InText[Reader.At] == '"'; Reader.SkipSpace())
	{
		const std::string Name{ Reader.ReadString() };
		Reader.Names.PushBack(Name);
		Reader.ReadValue(Name == InEntry ? &Result : nullptr, false);
		Reader.Names.PopBack();
	}
	return Result;
}

void Replace(std::string& InOutText, const JsonNumber& InNumber, const float InValue, const bool bInWhole)
{
	char Written[32];
	if (bInWhole)
	{
		std::snprintf(Written, sizeof(Written), "%ld", std::lround(InValue));
	}
	else
	{
		std::snprintf(Written, sizeof(Written), "%g", std::round(InValue * 1000.0f) / 1000.0f);
	}
	InOutText.replace(InNumber.Begin, InNumber.Length, Written);
}
} // namespace game::model::json_numbers
