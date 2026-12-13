#include "services/GlyphCoverage.h"

#include "model/base/Log.h"
#include "templates/TContainers.h"

#include "ft2build.h"
#include FT_FREETYPE_H

#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/ResourceId.h"
#include "ports/IFileSource.h"
#include "services/ResourceManager.h"
#include "services/StringsManager.h"

namespace game
{

namespace
{
	/** The letter InText starts with and the bytes it takes; a broken byte stands for itself. */
	char32_t DecodeUtf8(const std::string_view InText, size_t& OutLength)
	{
		const unsigned char First = static_cast<unsigned char>(InText.front());
		const size_t Length{ static_cast<size_t>(First >= 0xF0 ? 4 : First >= 0xE0 ? 3
																 : First >= 0xC0   ? 2
																				   : 1) };
		OutLength = 1;
		if (Length == 1 || Length > InText.size())
		{
			return First;
		}
		char32_t Letter{ static_cast<char32_t>(First & (0x7F >> Length)) };
		for (size_t Index = 1; Index < Length; ++Index)
		{
			Letter = (Letter << 6) | (static_cast<unsigned char>(InText[Index]) & 0x3F);
		}
		OutLength = Length;
		return Letter;
	}
}

TArray<std::string> GlyphCoverage::FindMissing(const std::string_view InLanguageId, const std::string_view InFontId)
{
	TArray<std::string> Missing;
	const FPersistentString Path{ GameContext::Get<ResourceManager>().ResolvePath(model::ResourceId(InFontId), model::ResourceKind::Font) };
	const std::string FontData{ Path.IsEmpty() ? std::string() : GameContext::Get().GetFileSource().Read(std::string(Path.View())).value_or(std::string()) };
	if (FontData.empty())
	{
		return Missing;
	}

	FT_Library Library{ nullptr };
	FT_Face Face{ nullptr };
	if (FT_Init_FreeType(&Library) != 0)
	{
		return Missing;
	}
	// The face reads straight from the loaded bytes, which outlive it.
	if (FT_New_Memory_Face(Library, reinterpret_cast<const FT_Byte*>(FontData.data()), static_cast<FT_Long>(FontData.size()), 0, &Face) == 0)
	{
		TSet<char32_t> Seen;
		for (const std::string& Text : GameContext::Get<StringsManager>().GetAllTexts(InLanguageId))
		{
			for (size_t Start = 0; Start < Text.size();)
			{
				size_t Length{ 0 };
				const char32_t Letter{ DecodeUtf8(std::string_view(Text).substr(Start), Length) };
				if (Letter > U' ' && Seen.Insert(Letter) && FT_Get_Char_Index(Face, static_cast<FT_ULong>(Letter)) == 0)
				{
					Missing.PushBack(Text.substr(Start, Length));
				}
				Start += Length;
			}
		}
		FT_Done_Face(Face);
	}
	FT_Done_FreeType(Library);
	return Missing;
}

void GlyphCoverage::ReportAll()
{
	const StringsManager& Strings{ GameContext::Get<StringsManager>() };
	for (const LanguageDef& Language : Strings.GetLanguages())
	{
		for (const bool bDecorative : { true, false })
		{
			const FPersistentString Override{ bDecorative ? Language.DecorativeFontId : Language.PlainFontId };
			const std::string_view FontId{ Override.IsEmpty() ? (bDecorative ? ids::fonts::Decorative : ids::fonts::Plain).GetName() : Override.View() };
			for (const std::string& Letter : FindMissing(Language.Id.View(), FontId))
			{
				model::Log::Info("GlyphCoverage: font %s has no glyph '%s' used by language %s", std::string(FontId).c_str(), Letter.c_str(), std::string(Language.Id.View()).c_str());
			}
		}
	}
}

} // namespace game
