#include "model/editor/JsonTextMerge.h"

#include "model/base/JsonValue.h"
#include "templates/TContainers.h"

namespace game::model::json_text
{
namespace
{
	constexpr std::string_view Space{ " \t\r\n" };

	/** Where a value of the original text stands, with the members or items inside it. */
	struct Span
	{
		std::size_t Begin{ 0 };
		std::size_t End{ 0 };
		/** The key of a member, empty for a list item. */
		std::string Name;
		/** Where the member (its key) or the item starts. */
		std::size_t EntryBegin{ 0 };
		TArray<Span> Inner;
	};

	/** Reads the spans of a text already known to be well formed. */
	struct Reader
	{
		std::string_view Text;
		std::size_t At{ 0 };

		void Skip()
		{
			while (At < Text.size() && (Space.find(Text[At]) != std::string_view::npos || Text[At] == ',' || Text[At] == ':'))
			{
				++At;
			}
		}

		void SkipString()
		{
			for (++At; At < Text.size() && Text[At] != '"'; ++At)
			{
				At += Text[At] == '\\' ? 1 : 0;
			}
			++At;
		}

		Span Read()
		{
			Skip();
			Span Result;
			Result.Begin = At;
			const char First{ At < Text.size() ? Text[At] : '\0' };
			if (First == '{' || First == '[')
			{
				++At;
				for (Skip(); At < Text.size() && Text[At] != '}' && Text[At] != ']'; Skip())
				{
					const std::size_t EntryBegin{ At };
					std::string Name;
					if (First == '{')
					{
						SkipString();
						Name = JsonValue::Parse(Text.substr(EntryBegin, At - EntryBegin)).AsString();
					}
					Span Child{ Read() };
					Child.Name = std::move(Name);
					Child.EntryBegin = EntryBegin;
					Result.Inner.PushBack(std::move(Child));
				}
				++At;
			}
			else if (First == '"')
			{
				SkipString();
			}
			else
			{
				while (At < Text.size() && Space.find(Text[At]) == std::string_view::npos && std::string_view(",]}").find(Text[At]) == std::string_view::npos)
				{
					++At;
				}
			}
			Result.End = At;
			return Result;
		}
	};

	/** A value on one line, as the configs are written by hand. */
	std::string Write(const JsonValue& InValue)
	{
		if (InValue.IsObject() || InValue.IsArray())
		{
			std::string Result;
			if (InValue.IsObject())
			{
				for (const auto& Member : InValue.GetMembers())
				{
					Result += (Result.empty() ? "" : ", ") + Write(JsonValue(std::string(Member.Key.View()))) + ": " + Write(Member.Value);
				}
				return Result.empty() ? "{}" : "{ " + Result + " }";
			}
			for (const JsonValue& Item : InValue.GetArray())
			{
				Result += (Result.empty() ? "" : ", ") + Write(Item);
			}
			return "[" + Result + "]";
		}
		std::string Result{ InValue.ToString() };
		const std::size_t Last{ Result.find_last_not_of(Space) };
		Result.erase(Last == std::string::npos ? 0 : Last + 1);
		return Result;
	}

	std::string Render(std::string_view InText, const Span& InSpan, const JsonValue& InBefore, const JsonValue& InAfter);

	/** A container written anew from its pieces, spaced as the original one was. */
	std::string Assemble(const std::string_view InText, const Span& InSpan, const TArray<std::string>& InPieces)
	{
		const char Open{ InText[InSpan.Begin] };
		const char Close{ InText[InSpan.End - 1] };
		if (InPieces.IsEmpty())
		{
			return std::string{ Open, Close };
		}
		const bool bHasEntries{ !InSpan.Inner.IsEmpty() };
		const std::string_view Head{ bHasEntries ? InText.substr(InSpan.Begin, InSpan.Inner.Front().EntryBegin - InSpan.Begin) : std::string_view() };
		const std::string_view Tail{ bHasEntries ? InText.substr(InSpan.Inner.Back().End, InSpan.End - InSpan.Inner.Back().End) : std::string_view() };
		std::string Separator{ ", " };
		if (InSpan.Inner.Size() > 1)
		{
			Separator = InText.substr(InSpan.Inner[0].End, InSpan.Inner[1].EntryBegin - InSpan.Inner[0].End);
		}
		else if (Head.find('\n') != std::string_view::npos)
		{
			Separator = "," + std::string(Head.substr(1));
		}
		std::string Result{ bHasEntries ? std::string(Head) : std::string(Open == '{' ? "{ " : "[") };
		for (std::size_t Index = 0; Index < InPieces.Size(); ++Index)
		{
			Result += (Index == 0 ? std::string() : Separator) + InPieces[Index];
		}
		return Result + (bHasEntries ? std::string(Tail) : std::string(Open == '{' ? " }" : "]"));
	}

	/** The original text of the container with some of its entries rendered anew, none added or removed. */
	std::string Splice(const std::string_view InText, const Span& InSpan, const TArray<std::string>& InValues)
	{
		std::string Result;
		std::size_t From{ InSpan.Begin };
		for (std::size_t Index = 0; Index < InSpan.Inner.Size(); ++Index)
		{
			const Span& Child{ InSpan.Inner[Index] };
			Result += std::string(InText.substr(From, Child.Begin - From)) + InValues[Index];
			From = Child.End;
		}
		return Result + std::string(InText.substr(From, InSpan.End - From));
	}

	std::string RenderObject(const std::string_view InText, const Span& InSpan, const JsonValue& InBefore, const JsonValue& InAfter)
	{
		TArray<std::string> Values;
		TArray<std::string> Pieces;
		bool bSameMembers{ true };
		for (const Span& Child : InSpan.Inner)
		{
			const std::string Old(InText.substr(Child.Begin, Child.End - Child.Begin));
			if (InBefore.Has(Child.Name) && !InAfter.Has(Child.Name))
			{
				bSameMembers = false;
				continue;
			}
			const std::string Value{ InAfter.Has(Child.Name) ? Render(InText, Child, InBefore.Get(Child.Name), InAfter.Get(Child.Name)) : Old };
			Values.PushBack(Value);
			Pieces.PushBack(std::string(InText.substr(Child.EntryBegin, Child.Begin - Child.EntryBegin)) + Value);
		}
		for (const auto& Member : InAfter.GetMembers())
		{
			const std::string_view Name{ Member.Key.View() };
			bool bWritten{ false };
			for (const Span& Child : InSpan.Inner)
			{
				bWritten = bWritten || Child.Name == Name;
			}
			// a default the writer spells out and the file leaves out stays left out
			if (!bWritten && (!InBefore.Has(Name) || InBefore.Get(Name) != Member.Value))
			{
				bSameMembers = false;
				Pieces.PushBack(Write(JsonValue(std::string(Name))) + ": " + Write(Member.Value));
			}
		}
		return bSameMembers ? Splice(InText, InSpan, Values) : Assemble(InText, InSpan, Pieces);
	}

	std::string RenderArray(const std::string_view InText, const Span& InSpan, const JsonValue& InBefore, const JsonValue& InAfter)
	{
		const JsonValue::Array& Before{ InBefore.GetArray() };
		const JsonValue::Array& After{ InAfter.GetArray() };
		const std::size_t Count{ Before.Size() };
		// which old item each new one is: an equal one first (moved or kept), then the one at its place
		TArray<int> Source;
		TArray<uint8_t> bTaken;
		Source.Resize(After.Size(), -1);
		bTaken.Resize(Count, 0);
		for (std::size_t Index = 0; Index < After.Size(); ++Index)
		{
			for (std::size_t Offset = 0; Offset < Count && Source[Index] < 0; ++Offset)
			{
				const std::size_t Old{ (Index + Offset) % Count };
				if (!bTaken[Old] && Before[Old] == After[Index])
				{
					Source[Index] = static_cast<int>(Old);
					bTaken[Old] = 1;
				}
			}
		}
		for (std::size_t Index = 0; Index < After.Size() && Index < Count; ++Index)
		{
			if (Source[Index] < 0 && !bTaken[Index])
			{
				Source[Index] = static_cast<int>(Index);
				bTaken[Index] = 1;
			}
		}
		TArray<std::string> Pieces;
		bool bSamePlaces{ After.Size() == Count };
		for (std::size_t Index = 0; Index < After.Size(); ++Index)
		{
			const int Old{ Source[Index] };
			bSamePlaces = bSamePlaces && Old == static_cast<int>(Index);
			Pieces.PushBack(Old < 0 ? Write(After[Index])
									: Render(InText, InSpan.Inner[static_cast<std::size_t>(Old)], Before[static_cast<std::size_t>(Old)], After[Index]));
		}
		return bSamePlaces ? Splice(InText, InSpan, Pieces) : Assemble(InText, InSpan, Pieces);
	}

	std::string Render(const std::string_view InText, const Span& InSpan, const JsonValue& InBefore, const JsonValue& InAfter)
	{
		if (InBefore == InAfter)
		{
			return std::string(InText.substr(InSpan.Begin, InSpan.End - InSpan.Begin));
		}
		const char First{ InText[InSpan.Begin] };
		if (First == '{' && InBefore.IsObject() && InAfter.IsObject())
		{
			return RenderObject(InText, InSpan, InBefore, InAfter);
		}
		if (First == '[' && InBefore.IsArray() && InAfter.IsArray() && InBefore.GetArray().Size() == InSpan.Inner.Size())
		{
			return RenderArray(InText, InSpan, InBefore, InAfter);
		}
		return Write(InAfter);
	}
}

std::string Merge(const std::string_view InOriginal, const std::string_view InBefore, const std::string_view InAfter)
{
	bool bOriginal{ false };
	bool bBefore{ false };
	bool bAfter{ false };
	JsonValue::Parse(InOriginal, &bOriginal);
	const JsonValue Before{ JsonValue::Parse(InBefore, &bBefore) };
	const JsonValue After{ JsonValue::Parse(InAfter, &bAfter) };
	if (!bOriginal || !bBefore || !bAfter)
	{
		return std::string(InAfter);
	}
	Reader Spans{ InOriginal };
	const Span Root{ Spans.Read() };
	return std::string(InOriginal.substr(0, Root.Begin)) + Render(InOriginal, Root, Before, After) + std::string(InOriginal.substr(Root.End));
}
} // namespace game::model::json_text
