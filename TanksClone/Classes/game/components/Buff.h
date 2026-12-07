#pragma once

#include <map>
#include <string>
#include <string_view>

#include "game/components/Stats.h"
#include "model/base/ConfigCatalog.h"
#include "model/base/MathTypes.h"
#include "templates/TContainers.h"

namespace game
{
/**
 * A temporary or permanent effect on a tank, defined in configs/balance/buffs.json:
 * stat modifiers, invulnerability and/or slow motion for everybody else.
 */
struct BuffDef
{
	FPersistentString Id;
	FPersistentString NameKey;
	float Duration = -1.0f;
	bool bInvulnerable = false;
	/** Below 1 the holder keeps its own speed while everything else runs this much slower. */
	float WorldTimeScale = 1.0f;
	FPersistentString Icon;
	model::Color IconColor;
	TArray<StatModifier> Modifiers;
};

/** All buffs the game knows. */
class BuffCatalog
{
public:
	BuffCatalog() = default;
	~BuffCatalog() = default;
	BuffCatalog(const BuffCatalog&) = delete;
	BuffCatalog& operator=(const BuffCatalog&) = delete;

	void Init();
	const BuffDef* Find(std::string_view InId) const;

private:
	model::ConfigCatalog<BuffDef> Buffs;
};

/** The buffs currently active on one tank. */
class BuffSet
{
public:
	struct Active
	{
		BuffDef Def;
		float Remaining;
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
} // namespace game
