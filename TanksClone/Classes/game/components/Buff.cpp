#include "game/components/Buff.h"

#include <algorithm>

#include "model/base/Log.h"

#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/components/StatsLoader.h"
#include "services/ConfigRefs.h"
#include "services/ResourceManager.h"
#include "templates/TContainers.h"
#include "model/base/MathTypes.h"

namespace game
{

void BuffCatalog::Init()
{
	Buffs.Clear();

	const model::IConfigNode* const List = config_refs::FindChild(ids::configs::Buffs, "buffs");
	if (!List)
	{
		return;
	}

	const model::IConfigNode* const IconList = config_refs::FindChild(ids::configs::BuffLooks, "buffs");

	for (std::size_t Index = 0; Index < List->GetItemCount(); ++Index)
	{
		const model::IConfigNode& Item{ *List->GetItem(Index) };

		model::BuffDef CurrentDef;
		CurrentDef.Id = FPersistentString{ Item.GetValueOr("id", "") };
		CurrentDef.NameKey = FPersistentString{ Item.GetValueOr("name", std::string(CurrentDef.Id.View())) };
		CurrentDef.Duration = Item.GetValueOr("duration", -1.0f);
		CurrentDef.bInvulnerable = Item.GetValueOr("invulnerable", false);
		CurrentDef.MaxStacks = std::max(1, Item.GetValueOr("max_stacks", 1));
		CurrentDef.StopLossShare = Item.GetValueOr("stop_loss_share", 0.0f);
		CurrentDef.WorldTimeScale = std::clamp(Item.GetValueOr("world_time_scale", 1.0f), 0.05f, 1.0f);
		const model::IConfigNode* const IconNode = IconList ? IconList->FindChild(CurrentDef.Id.View()) : nullptr;
		if (!IconNode)
		{
			model::Log::Error("BuffCatalog: no icon for buff %s in the buff icons config", std::string(CurrentDef.Id.View()).c_str());
		}
		CurrentDef.Icon = FPersistentString{ IconNode ? IconNode->GetValueOr("icon", "boom3") : "boom3" };
		model::Color IconColor;
		if (IconNode && IconNode->TryRead("icon_color", IconColor))
		{
			CurrentDef.IconColor = IconColor;
		}
		if (const model::IConfigNode* const Modifiers = Item.FindChild("modifiers"))
		{
			CurrentDef.Modifiers = StatsLoader::ReadModifiers(*Modifiers);
		}
		if (!CurrentDef.Id.IsEmpty())
		{
			Buffs.Add(CurrentDef);
		}
	}
}

const model::BuffDef* BuffCatalog::Find(const std::string_view InId) const
{
	const model::BuffDef* const Found = Buffs.Find(InId);
	if (!Found)
	{
		model::Log::Error("BuffCatalog: unknown buff %.*s", static_cast<int>(InId.size()), InId.data());
	}
	return Found;
}

} // namespace game
