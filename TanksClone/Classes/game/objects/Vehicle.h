#pragma once

#include <memory>

#include <string_view>

#include "game/ai/PlayerBot.h"
#include "game/ai/TankAi.h"
#include "game/components/Ability.h"
#include "game/components/Buff.h"
#include "game/components/Stats.h"
#include "game/components/Weapon.h"
#include "game/objects/MovableObject.h"
#include "game/objects/TankDef.h"
#include "model/combat/HitResolver.h"
#include "model/combat/PhaseTracker.h"
#include "model/render/TankColors.h"
#include "templates/TFunction.h"
#include "templates/TUniquePtr.h"
#include "templates/TContainers.h"

namespace game::model
{
struct DifficultyDef;
}

namespace game
{

class Vehicle;
using FVehicleHandle = THandle<Vehicle>;
/**
 * A tank, either the player's or an enemy's. What it can do comes from data:
 * - stats (health, damage, armor, speed, reload, ammo) are base values from the config,
 * changed by buffs (permanent ones from upgrades, timed ones from abilities and bonuses);
 * - abilities (Shoot, shield...) are listed in the config;
 * - "ai" makes it drive itself.
 */
class Vehicle : public MovableObject
{
public:
	/** Builds the vehicle without a view; the factory attaches one. */
	static FVehicleHandle Create();

	~Vehicle() override;

	void Configure(const model::JsonValue::Object& InData) override;
	void ApplyDef(const TankDef& InDef);

	const StatSet& GetStats() const;
	BuffSet& GetBuffs();
	const BuffSet& GetBuffs() const;
	void RefreshStats();
	/** The cheat and test buff: damage is absorbed until it is switched off. */
	void SetCheatInvulnerable(bool bInOn);
	bool IsCheatInvulnerable() const;
	bool IsOnMarklessGround() const { return bOnMarklessGround; }
	/** The player slot whose colours the tank is drawn in ("color_slot", from 0; see "slots" in configs/looks/tank_look.json). */
	int GetColorSlot() const { return ColorSlot; }
	void SetColorSlot(const int InSlot) { ColorSlot = InSlot < 0 ? 0 : InSlot; }
	const model::TankSlotColors& GetColors() const { return Colors; }
	void SetColors(const model::TankSlotColors& InColors);
	bool IsConcealed() const { return ConcealSightTiles > 0.0f && RevealTimer <= 0.0f; }
	float GetConcealSightTiles() const { return ConcealSightTiles; }
	void RestoreFull();

	size_t GetAbilityCount() const;
	const Ability* GetAbility(size_t InIndex) const;
	bool UseAbility(size_t InIndex);
	void SetFrozen(bool bInFrozen);
	bool IsFrozen() const { return bFrozen; }
	bool IsImmobilized() const;
	/** Slowed or stopped by side hits: another tank ramming its side shoves it. */
	bool IsPushable() const;
	void SetBulletClash(bool bInClash);
	void SetFriendlyFire(bool bInFriendlyFire);
	void SetAiSuspended(bool bInSuspended);
	/** A player who leaves hands the tank to a bot with the preset; an invalid preset gives it back to a human. */
	void SetBotDriven(const model::ResourceId& InPreset);
	bool IsBotDriven() const { return BotBrain != nullptr; }
	/** The tank of a player who left: it earns no coins. Allies and bosses run by a bot are not such tanks. */
	void SetLeftByPlayer(const bool bInLeft) { bLeftByPlayer = bInLeft; }
	bool IsLeftByPlayer() const { return bLeftByPlayer; }
	/** The player's seat the tank belongs to; -1 for everybody else. */
	void SetSeat(const std::size_t InSeat) { Seat = static_cast<std::int8_t>(InSeat); }
	/** What this tank's hits are credited to. */
	DamageSource GetDamageSource() const;
	bool IsAiSuspended() const;
	bool UseSecondaryAbility();
	bool Shoot();
	/** The one entry for whoever drives the tank (keys, bot, AI, script, replay). True when the command did something. */
	bool Control(ECommandType InCommand);
	/** Told every command that did something: what a replay keeps. */
	/** Who turns slow motion on and off for this tank (the level, for the player's only). */
	/** Uses the ready ability bound to this input action. */
	bool UseButtonAbility(std::string_view InButton);
	std::string_view GetAbilityButton(size_t InIndex) const;
	void UnlockAbility(std::string_view InBuffId);
	void ImproveAbility(std::string_view InBuffId, float InCooldownScale);
	float GetWorldTimeScale() const override { return Buffs.GetWorldTimeScale(); }
	void SetControlListener(const TFunction<void(ECommandType)>& InListener) { ControlListener = InListener; }
	bool Fire();
	bool IsShotQueued() const;
	void SetTriggerHeld(bool bInHeld);
	bool IsTriggerHeld() const;
	bool EnableAutoFire(std::string_view InWeaponId);
	bool CanAutoFire() const;
	bool UnlockWeapon(std::string_view InWeaponId);
	bool ImproveWeapon(std::string_view InWeaponId, int InDamageBonus, float InReloadScale);
	int GetShotDamage(const WeaponDef& InWeapon) const;
	void ApplyDifficulty(const model::DifficultyDef& InMode);
	TankAi* GetAi() const;
	float GetBulletSpeedScale() const;

	size_t GetWeaponCount() const;
	const WeaponDef& GetActiveWeapon() const;
	size_t GetActiveWeaponIndex() const;
	bool SwitchWeapon();
	bool FireExtra(const WeaponDef& InWeapon);
	bool SelectWeapon(size_t InIndex);
	bool CanFireActiveWeapon() const;

	void AddAmmo(int InAmount);
	void SetAmmo(int InAmount);
	int GetAmmo() const;
	int GetMaxAmmo() const;
	bool HasUnlimitedAmmo() const;
	int GetArmor() const;
	float GetReloadProgress() const;
	float GetReloadRemaining() const;
	bool HasBulletClash() const { return bBulletClash; }

	int GetDamage() const override;

	EEnemyType GetEnemyType() const;
	int GetScoreReward() const;
	int GetCoinReward() const;
	FPersistentString GetDropTable() const;
	FPersistentString GetSplitInto() const;
	int GetSplitCount() const;
	float GetSplitSpacingTiles() const;
	int GetPhase() const;
	bool HasPhases() const;
	void SetOnPhaseCallback(const TFunction<void(Vehicle&, const TankPhaseDef&)>& InCallback);

	void ApplyDamage(int InDamage, DamageSource InSource) override;
	void ApplyDamageFrom(int InDamage, DamageSource InSource, const model::Vec2f& InShotDirection);
	bool HasFrontalShield() const;
	bool CannotCrossGroundAt(const model::Vec2f& InPosition) const;
	void OnCommandReceived(const GameCommand& InCommand) override;

protected:
	void Update(float InDelta) override;
	bool IsBlockedByGround(const model::Vec2f& InPosition) const override;
	bool UsesRoundBody() const override { return true; }
	void OnBlocked() override;
	bool PushAhead(float InStep) override;
	void OnTurnFinished() override;
	bool SpawnVolley(const WeaponDef& InWeapon);
	float FindFoeAhead() const;
	void UpdateBurst(float InDelta);
	void OnKilled() override;
	/** Puts the solid wreck where the tank stood. */
	void LeaveWreck();

private:
	Vehicle();

	bool Build() override;
	void ShowWeaponTurret();
	void UpdatePhases();
	void StartPhase(const TankPhaseDef& InPhase);
	void AddAbility(const AbilityDef& InDef);
	void AddPermanentBuff(std::string_view InId);
	float GetActiveReloadTime() const;

	StatSet Stats;
	BuffSet Buffs;
	TArray<TUniquePtr<Ability>> Abilities;
	TArray<WeaponDef> Weapons;
	model::ResourceId HitSound;
	model::ResourceId ArmorSound;
	model::ResourceId ExplodeSound;
	TArray<float> ReloadTimers;
	TArray<float> Heat;
	TArray<float> SinceShot;
	size_t ActiveWeapon{ 0 };
	bool bUnlimitedAmmo{ false };
	bool bTriggerHeld{ false };
	TFunction<void(ECommandType)> ControlListener;
	TArray<AbilityDef> LockedAbilities;
	bool bShotQueued{ false };
	TArray<WeaponDef> LockedWeapons;
	int BurstLeft{ 0 };
	float BurstTimer{ 0.0f };
	size_t BurstWeapon{ 0 };

	int Ammo{ 0 };

	TUniquePtr<TankAi> Ai;
	TUniquePtr<PlayerBot> BotBrain;
	bool bOnMarklessGround{ false };
	float PushSpeedShare{ 0.5f };
	int ColorSlot{ 0 };
	model::TankSlotColors Colors;
	float ConcealSightTiles{ 0.0f };
	float ConcealOpacity{ 1.0f };
	float ConcealRevealTime{ 0.0f };
	float RevealTimer{ 0.0f };
	bool bConcealApplied{ false };
	void UpdateConcealment(float InDelta);
	void UpdateGround();
	model::SideHitTracker SideLoss;
	void OnSideHit(int InHealthLost);
	bool bFrozen{ false };
	bool bAiSuspended{ false };
	bool bLeftByPlayer{ false };
	std::int8_t Seat{ -1 };
	EEnemyType EnemyKind{ EEnemyType::Medium };
	int ScoreReward{ 100 };
	int CoinReward{ 10 };
	float DamageScale{ 1.0f };
	float ReloadDifficulty{ 1.0f };
	float BulletSpeedScale{ 1.0f };
	float GroundSpeedScale{ 1.0f };
	float CooldownScale{ 1.0f };
	bool bFriendlyFire{ false };
	float FriendlyFireShare{ 1.0f };
	bool bBulletClash{ false };
	TArray<AbilityDef> AbilityDefs;
	FPersistentString DropTable;
	FPersistentString SplitInto;
	int SplitCount{ 0 };
	float SplitSpacingTiles{ 0.0f };
	bool bFrontalShield{ false };
	float RearDamageScale{ 1.0f };
	TArray<TankPhaseDef> Phases;
	model::PhaseTracker PhaseState;
	TFunction<void(Vehicle&, const TankPhaseDef&)> OnPhaseCallback;
};
} // namespace game
