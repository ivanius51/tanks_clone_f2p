#pragma once

#include <string_view>

#include "model/combat/AbilityDef.h"
#include "model/component/Component.h"
#include "templates/TContainers.h"

namespace game::model
{
/**
 * The ability definitions of one tank: the ones it has and the ones an upgrade can still unlock. The running
 * abilities are game objects that need the tank, so the tank keeps them in the same order as these definitions and
 * asks this component for the definition (with the difficulty's cool-down scale) to configure each with.
 */
class AbilityLoadout final : public IComponent
{
public:
	void Clear();
	/** Remembers a definition that is not usable until an upgrade unlocks it. */
	void AddLocked(const AbilityDef& InDef);
	/** Adds a definition the tank now has; its index matches the running ability the tank adds next. */
	void Add(const AbilityDef& InDef);

	int GetCount() const { return static_cast<int>(Defs.Size()); }
	const AbilityDef& GetDef(const int InIndex) const { return Defs[static_cast<std::size_t>(InIndex)]; }
	/** The definition to configure the running ability with: its cool-down times the difficulty's scale. */
	AbilityDef GetScaled(int InIndex, float InCooldownScale) const;

	/** Every locked definition whose buff is this one. */
	TArray<AbilityDef> FindLocked(std::string_view InBuffId) const;
	/** Scales the cool-down of the abilities with this buff; returns their indices so the tank can reconfigure them. */
	TArray<int> Improve(std::string_view InBuffId, float InCooldownScale);

private:
	TArray<AbilityDef> Defs;
	TArray<AbilityDef> Locked;
};
} // namespace game::model
