#include "model/stats/Buff.h"

#include <algorithm>

namespace game::model
{

void BuffSet::Add(const BuffDef& InDef)
{
	for (auto& CurrentActive : ActiveBuffs)
	{
		if (CurrentActive.Def.Id == InDef.Id)
		{
			CurrentActive.Def = InDef;
			CurrentActive.Remaining = InDef.Duration;
			CurrentActive.Stacks = std::min(CurrentActive.Stacks + 1, InDef.MaxStacks);
			return;
		}
	}
	ActiveBuffs.PushBack({ InDef, InDef.Duration, 1 });
}

void BuffSet::Remove(std::string_view InId)
{
	ActiveBuffs.Erase(std::remove_if(ActiveBuffs.begin(), ActiveBuffs.end(),
						  [&InId](const Active& InActive)
						  { return InActive.Def.Id == InId; }),
		ActiveBuffs.end());
}

bool BuffSet::Update(const float InDelta)
{
	bool bExpired{ false };
	for (auto& CurrentActive : ActiveBuffs)
	{
		if (CurrentActive.Def.Duration >= 0.0f)
		{
			CurrentActive.Remaining -= InDelta;
			bExpired = bExpired || CurrentActive.Remaining <= 0.0f;
		}
	}
	if (bExpired)
	{
		ActiveBuffs.Erase(std::remove_if(ActiveBuffs.begin(), ActiveBuffs.end(),
							  [](const Active& InActive)
							  { return InActive.Def.Duration >= 0.0f && InActive.Remaining <= 0.0f; }),
			ActiveBuffs.end());
	}
	return bExpired;
}

TArray<StatModifier> BuffSet::CollectModifiers() const
{
	TArray<StatModifier> Result;
	for (const auto& CurrentActive : ActiveBuffs)
	{
		for (int Stack = 0; Stack < CurrentActive.Stacks; ++Stack)
		{
			Result.Insert(Result.end(), CurrentActive.Def.Modifiers.begin(), CurrentActive.Def.Modifiers.end());
		}
	}
	return Result;
}

bool BuffSet::IsInvulnerable() const
{
	return std::any_of(ActiveBuffs.begin(), ActiveBuffs.end(), [](const Active& InActive)
		{ return InActive.Def.bInvulnerable; });
}

float BuffSet::GetWorldTimeScale() const
{
	float Result{ 1.0f };
	for (const auto& CurrentActive : ActiveBuffs)
	{
		Result = std::min(Result, CurrentActive.Def.WorldTimeScale);
	}
	return Result;
}

bool BuffSet::Has(const std::string_view InId) const
{
	return std::any_of(ActiveBuffs.begin(), ActiveBuffs.end(), [InId](const Active& InActive)
		{ return InActive.Def.Id.View() == InId; });
}

const TArray<BuffSet::Active>& BuffSet::GetActive() const
{
	return ActiveBuffs;
}

} // namespace game::model
