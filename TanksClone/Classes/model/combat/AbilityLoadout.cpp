#include "model/combat/AbilityLoadout.h"

namespace game::model
{

void AbilityLoadout::Clear()
{
	Defs.Clear();
	Locked.Clear();
}

void AbilityLoadout::AddLocked(const AbilityDef& InDef)
{
	Locked.PushBack(InDef);
}

void AbilityLoadout::Add(const AbilityDef& InDef)
{
	Defs.PushBack(InDef);
}

AbilityDef AbilityLoadout::GetScaled(const int InIndex, const float InCooldownScale) const
{
	AbilityDef Scaled{ GetDef(InIndex) };
	Scaled.Cooldown *= InCooldownScale;
	return Scaled;
}

TArray<AbilityDef> AbilityLoadout::FindLocked(const std::string_view InBuffId) const
{
	TArray<AbilityDef> Found;
	for (const AbilityDef& CurrentDef : Locked)
	{
		if (CurrentDef.BuffId.View() == InBuffId)
		{
			Found.PushBack(CurrentDef);
		}
	}
	return Found;
}

TArray<int> AbilityLoadout::Improve(const std::string_view InBuffId, const float InCooldownScale)
{
	TArray<int> Changed;
	for (std::size_t Index = 0; Index < Defs.Size(); ++Index)
	{
		if (Defs[Index].BuffId.View() == InBuffId)
		{
			Defs[Index].Cooldown *= InCooldownScale;
			Changed.PushBack(static_cast<int>(Index));
		}
	}
	return Changed;
}

} // namespace game::model
