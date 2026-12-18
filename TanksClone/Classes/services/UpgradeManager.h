#pragma once

#include <string>
#include <string_view>
#include <utility>

#include "model/stats/Stats.h"
#include "model/base/ConfigCatalog.h"
#include "templates/TContainers.h"

namespace game
{
class Vehicle;
struct PlayerProfile;

/**
 * One thing the player can buy several times, defined in configs/progression/upgrades.json.
 * Each bought level applies "modifiers" once more, as a permanent buff on the player's tank.
 */
struct UpgradeDef
{
	FPersistentString Id;
	FPersistentString NameKey;
	int MaxLevel{ 1 };
	int BaseCost{ 0 };
	int CostStep{ 0 };
	TArray<model::StatModifier> Modifiers;
	FPersistentString AutoFireWeapon;
	FPersistentString UnlockWeapon;
	/** Buff id of a locked ability this opens. */
	FPersistentString UnlockAbility;
	/** Buff id of the ability whose cooldown each level scales. */
	FPersistentString Ability;
	float AbilityCooldown{ 1.0f };
	FPersistentString Weapon;
	int WeaponDamage{ 0 };
	float WeaponReload{ 1.0f };
	FPersistentString Requires;
	int RequiresLevel{ 1 };
	FPersistentString Branch;
	int Step{ 0 };
	FPersistentString Icon;
	FPersistentString HiddenUntil;
};

/**
 * The shop: knows what can be bought, what it costs and gives the bought upgrades to the tank. Levels belong to the
 * profile asked about; every purchase is paid from the owner's coins.
 */
class UpgradeManager
{
public:
	UpgradeManager() = default;
	~UpgradeManager() = default;
	UpgradeManager(const UpgradeManager&) = delete;
	UpgradeManager& operator=(const UpgradeManager&) = delete;

	void Init();

	const TArray<UpgradeDef>& GetUpgrades() const;
	int GetLevel(const PlayerProfile& InProfile, const std::string_view InId) const;
	int GetNextCost(const PlayerProfile& InProfile, const std::string_view InId) const;
	bool CanBuy(const PlayerProfile& InProfile, const std::string_view InId) const;
	bool IsOpen(const PlayerProfile& InProfile, const std::string_view InId) const;
	bool IsHidden(const std::string_view InId) const;
	const UpgradeDef* GetRequirement(const std::string_view InId) const;
	bool Buy(PlayerProfile& InProfile, const std::string_view InId);

	/** Gives the tank the bought levels (id, level) and fills it up. */
	void ApplyTo(Vehicle& InTank, const TArray<std::pair<std::string, int>>& InLevels) const;
	/** The layout editor's new icon, so the shop shows it before a restart. */
	void SetIcon(std::string_view InId, std::string_view InIcon);

private:
	const UpgradeDef* Find(std::string_view InId) const;

	model::ConfigCatalog<UpgradeDef> Upgrades;
};
} // namespace game
