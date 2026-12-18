#pragma once

#include <string_view>

#include "model/base/MathTypesFwd.h"
#include "model/component/Component.h"
#include "model/stats/Stats.h"
#include "templates/TContainers.h"
#include "templates/TStoredString.h"

namespace game::model
{
/**
 * A temporary or permanent effect on a tank, defined in configs/balance/buffs.json:
 * stat modifiers, invulnerability and/or slow motion for everybody else.
 */
struct BuffDef
{
	FPersistentString Id;
	FPersistentString NameKey;
	float Duration{ -1.0f };
	bool bInvulnerable{ false };
	/** Below 1 the holder keeps its own speed while everything else runs this much slower. */
	float WorldTimeScale{ 1.0f };
	/** A repeated hit stacks the buff up to this many times (each stack applies the modifiers again). */
	int MaxStacks{ 1 };
	/** Above 0 the buff is a debuff that damage triggers: losing more than this share of max health to side hits applies it. */
	float StopLossShare{ 0.0f };
	FPersistentString Icon;
	Color IconColor;
	TArray<StatModifier> Modifiers;
};

/** The buffs currently active on one tank. */
class BuffSet final : public IComponent
{
public:
	struct Active
	{
		BuffDef Def;
		float Remaining;
		int Stacks{ 1 };
	};

	void Add(const BuffDef& InDef);
	void Remove(std::string_view InId);

	bool Update(float InDelta);

	TArray<StatModifier> CollectModifiers() const;
	bool IsInvulnerable() const;
	float GetWorldTimeScale() const;
	bool Has(std::string_view InId) const;
	const TArray<Active>& GetActive() const;

private:
	TArray<Active> ActiveBuffs;
};
} // namespace game::model
