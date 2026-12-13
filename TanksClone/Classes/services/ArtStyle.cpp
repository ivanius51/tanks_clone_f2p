#include "services/ArtStyle.h"

#include <algorithm>

#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "model/base/Log.h"
#include "services/ConfigRefs.h"
#include "services/ProfileManager.h"
#include "templates/TContainers.h"

namespace game
{
const ArtStyleDef& GetArtStyleDef(const int InStyle)
{
	static const TArray<ArtStyleDef> Styles = []()
	{
		TArray<ArtStyleDef> Result;
		const model::IConfigNode& Values{ GameContext::Get<ConfigReader>().GetConfig(config_refs::ResolveId(ids::configs::Display)) };
		if (const model::IConfigNode* const List = Values.FindChild("art_styles"))
		{
			for (size_t Index = 0; Index < List->GetItemCount(); ++Index)
			{
				const model::IConfigNode& Entry{ *List->GetItem(Index) };
				ArtStyleDef Style;
				Style.Textures = Entry.GetValueOr("hd_textures", true) ? ETextureQuality::Hd : ETextureQuality::Sd;
				Style.bSmooth = Entry.GetValueOr("smooth", Style.bSmooth);
				Style.bWallMerge = Entry.GetValueOr("wall_merge", Style.bWallMerge);
				Style.bTilt = Entry.GetValueOr("tilt", Style.bTilt);
				Style.bShadows = Entry.GetValueOr("shadows", Style.bShadows);
				Style.bTankShadow = Entry.GetValueOr("tank_shadow", Style.bTankShadow);
				Style.bTurnRuts = Entry.GetValueOr("turn_ruts", Style.bTurnRuts);
				Style.WallView = model::ParseWallViewMode(Entry.GetValueOr("wall_view", "top_down"));
				Result.PushBack(Style);
			}
		}
		if (Result.Size() != static_cast<size_t>(ArtStyleCount))
		{
			model::Log::Error("ArtStyle: art_styles must list %d styles", ArtStyleCount);
			Result.Resize(static_cast<size_t>(ArtStyleCount));
		}
		return Result;
	}();
	return Styles[static_cast<size_t>(std::clamp(InStyle, 0, ArtStyleCount - 1))];
}

const ArtStyleDef& GetActiveArtStyle()
{
	return GetArtStyleDef(GameContext::Get<ProfileManager>().GetSettings().ArtStyle);
}
} // namespace game
