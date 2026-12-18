#include "game/objects/Vehicle.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/EventReport.h"
#include "game/ObjectsFactory.h"
#include "game/control/GameCommand.h"
#include "model/combat/LobFlight.h"
#include "model/combat/ShotSide.h"
#include "model/physics/Collision.h"
#include "model/tilemerge/TileMergeSettings.h"
#include "model/base/SimulationClock.h"
#include "services/AudioManager.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "game/objects/Wall.h"
#include "view/cocos/fx/SpriteLight.h"
#include "services/GroundManager.h"
#include "services/ProfileManager.h"
#include "services/ResourceManager.h"
#include "templates/TContainers.h"
#include "model/progression/DifficultyBook.h"
#include "ports/IMergedWalls.h"
#include "model/base/MathTypes.h"
#include "ports/IAudioOutput.h"
#include "model/base/ConfigNode.h"
#include "model/base/ResourceId.h"

namespace game
{

namespace
{
	model::WeaponTiming TimingOf(const WeaponDef& InWeapon)
	{
		return { InWeapon.HeatShots, InWeapon.CoolTime, InWeapon.CoolDelay, InWeapon.BurstCount, InWeapon.BurstInterval };
	}

	constexpr float MuzzleDistance{ TileSize * 0.6f };
	constexpr float MineBackFraction{ 0.35f }; // a dropped mine lies this share of the muzzle distance behind the tank, near its centre
	constexpr float RadiansToDegrees{ 180.0f / 3.14159265358979323846f };

}

Vehicle::Vehicle() = default;

void Vehicle::Configure(const model::JsonValue::Object& InData)
{
	MovableObject::Configure(InData);
	SetColorSlot(DataConverter::GetInt(InData, "color_slot", ColorSlot));
	PushSpeedShare = std::clamp(DataConverter::GetFloat(InData, "push_speed_share", PushSpeedShare), 0.0f, 1.0f);
}
Vehicle::~Vehicle() = default;

FVehicleHandle Vehicle::Create()
{
	FVehicleHandle CurrentTank(new Vehicle());
	return CurrentTank->Build() ? CurrentTank : nullptr;
}

bool Vehicle::Build()
{
	const bool bResult{ MovableObject::Build() };
	SetType(EObjectType::Vehicle);
	return bResult;
}

void Vehicle::SetColors(const model::TankSlotColors& InColors)
{
	Colors = InColors;
	GetAttachments().Pulse("light");
}

void Vehicle::ApplyDef(const TankDef& InDef)
{
	Components.Ammo.SetUnlimited(InDef.MaxAmmo < 0);
	Components.Stats.SetBase(model::StatType::MaxHealth, static_cast<float>(GetMaxHealth()));
	Components.Stats.SetBase(model::StatType::Damage, static_cast<float>(MovableObject::GetDamage()));
	Components.Stats.SetBase(model::StatType::Armor, InDef.Armor);
	Components.Stats.SetBase(model::StatType::Speed, GetSpeed());
	Components.Stats.SetBase(model::StatType::ReloadTime, InDef.ReloadTime);
	Components.Stats.SetBase(model::StatType::MaxAmmo, static_cast<float>(std::max(0, InDef.MaxAmmo)));
	Components.Stats.SetBase(model::StatType::TurnSpeed, 1.0f);

	Weapons.Clear();
	LockedWeapons.Clear();
	Components.Weapons.Clear();
	for (const WeaponDef& Weapon : InDef.Weapons)
	{
		(Weapon.bLocked ? LockedWeapons : Weapons).PushBack(Weapon);
		if (!Weapon.bLocked)
		{
			Components.Weapons.Add(TimingOf(Weapon));
		}
	}
	HitSound = InDef.HitSound;
	ArmorSound = InDef.ArmorSound;
	ExplodeSound = InDef.ExplodeSound;
	ShowWeaponTurret();

	Abilities.Clear();
	AbilityDefs.Clear();
	LockedAbilities.Clear();
	for (const AbilityDef& CurrentDef : InDef.Abilities)
	{
		if (CurrentDef.bLocked)
		{
			LockedAbilities.PushBack(CurrentDef);
		}
		else
		{
			AddAbility(CurrentDef);
		}
	}
	for (const FPersistentString CurrentId : InDef.PermanentBuffs)
	{
		AddPermanentBuff(CurrentId.View());
	}
	Phases = InDef.Phases;
	TArray<float> Thresholds;
	for (const TankPhaseDef& Phase : Phases)
	{
		Thresholds.PushBack(Phase.HealthBelow);
	}
	Components.Phases.Configure(Thresholds);

	EnemyKind = InDef.EnemyKind;
	Components.Rewards.Configure(InDef.ScoreReward, InDef.CoinReward, InDef.DropTable, InDef.SplitInto, InDef.SplitCount, InDef.SplitSpacingTiles);
	bFrontalShield = InDef.bFrontalShield;
	RearDamageScale = InDef.RearDamageScale;
	// "Bot" tanks are driven by the player bot's logic with a saved table preset; the others by the enemy AI.
	const bool bBot{ InDef.Ai == EAiType::Bot && InDef.BotPreset.IsValid() };
	BotBrain.Reset(bBot ? new PlayerBot(*this, InDef.BotPreset) : nullptr);
	Ai.Reset(InDef.Ai != EAiType::None && !bBot ? new TankAi(*this, InDef.Ai == EAiType::Bot ? EAiType::Hunter : InDef.Ai) : nullptr);
	if (Ai)
	{
		Ai->ApplyFeatures(InDef.AiFeatures);
	}

	RefreshStats();
	RestoreFull();
}

void Vehicle::AddAbility(const AbilityDef& InDef)
{
	if (auto CurrentAbility = CreateAbility(InDef.Type.View()))
	{
		AbilityDef Scaled{ InDef };
		Scaled.Cooldown *= Components.Difficulty.GetCooldownScale();
		CurrentAbility->Configure(Scaled);
		Abilities.PushBack(std::move(CurrentAbility));
		AbilityDefs.PushBack(InDef);
	}
}

void Vehicle::AddPermanentBuff(const std::string_view InId)
{
	if (const model::BuffDef* Buff = GameContext::Get<BuffCatalog>().Find(InId))
	{
		model::BuffDef Permanent{ *Buff };
		Permanent.Duration = -1.0f;
		Components.Buffs.Add(Permanent);
	}
}

bool Vehicle::HasPhases() const
{
	return !Phases.IsEmpty();
}

int Vehicle::GetPhase() const
{
	return Components.Phases.GetCurrentPhase();
}

void Vehicle::SetOnPhaseCallback(const TFunction<void(Vehicle&, const TankPhaseDef&)>& InCallback)
{
	OnPhaseCallback = InCallback;
}

void Vehicle::UpdatePhases()
{
	if (Phases.IsEmpty() || IsDestroying() || GetMaxHealth() <= 0)
	{
		return;
	}
	for (const int Index : Components.Phases.Update(static_cast<float>(GetHealth()) / GetMaxHealth()))
	{
		StartPhase(Phases[Index]);
	}
}

void Vehicle::StartPhase(const TankPhaseDef& InPhase)
{
	for (const AbilityDef& CurrentDef : InPhase.Abilities)
	{
		AddAbility(CurrentDef);
	}
	for (const FPersistentString CurrentId : InPhase.Buffs)
	{
		AddPermanentBuff(CurrentId.View());
	}
	RefreshStats();
	GameContext::Get<AudioManager>().Play(InPhase.Sound);
	if (OnPhaseCallback)
	{
		OnPhaseCallback(*this, InPhase);
	}
}

const model::StatSet& Vehicle::GetStats() const
{
	return Components.Stats;
}

model::BuffSet& Vehicle::GetBuffs()
{
	return Components.Buffs;
}

const model::BuffSet& Vehicle::GetBuffs() const
{
	return Components.Buffs;
}

void Vehicle::SetCheatInvulnerable(const bool bInOn)
{
	constexpr std::string_view CheatBuffId{ "cheat_invulnerable" };
	if (bInOn)
	{
		model::BuffDef Cheat;
		Cheat.Id = FPersistentString{ CheatBuffId };
		Cheat.bInvulnerable = true;
		Cheat.Duration = -1.0f;
		Components.Buffs.Add(Cheat);
	}
	else
	{
		Components.Buffs.Remove(CheatBuffId);
	}
	RefreshStats();
}

bool Vehicle::IsCheatInvulnerable() const
{
	return Components.Buffs.Has("cheat_invulnerable");
}

void Vehicle::RefreshStats()
{
	Components.Stats.ApplyModifiers(Components.Buffs.CollectModifiers());

	SetSpeed(Components.Stats.Get(model::StatType::Speed) * GroundSpeedScale);
	SetTurnSpeed(Components.Stats.Get(model::StatType::TurnSpeed));
	RescaleMaxHealth(Components.Stats.GetInt(model::StatType::MaxHealth));
	Components.Ammo.Clamp(GetMaxAmmo());
	GetAttachments().Add({ "shield", "shield", "center", "", "", Components.Buffs.IsInvulnerable() });
	GetAttachments().Add({ "shadow", "shadow", "center", "", "", true });
	GetAttachments().Add({ "tilt", "tilt", "center", "", "", true });
	GetAttachments().Add({ "light", "light", "center", "", "", true });
	Components.Describe(GetAttachments());
}

// A translucent bubble around the tank while it is invulnerable.
void Vehicle::RestoreFull()
{
	Heal(GetMaxHealth());
	Components.Ammo.Fill(GetMaxAmmo());
}

size_t Vehicle::GetAbilityCount() const
{
	return Abilities.Size();
}

const Ability* Vehicle::GetAbility(const size_t InIndex) const
{
	return InIndex < Abilities.Size() ? Abilities[InIndex].Get() : nullptr;
}

bool Vehicle::UseAbility(const size_t InIndex)
{
	return InIndex < Abilities.Size() && !IsDestroying() && Abilities[InIndex]->Activate(*this);
}

bool Vehicle::UseButtonAbility(const std::string_view InButton)
{
	for (size_t Index = 0; Index < Abilities.Size(); ++Index)
	{
		if (AbilityDefs[Index].Button.View() == InButton && Abilities[Index]->GetReadiness() >= 1.0f && UseAbility(Index))
		{
			return true;
		}
	}
	return false;
}

std::string_view Vehicle::GetAbilityButton(const size_t InIndex) const
{
	return InIndex < AbilityDefs.Size() ? AbilityDefs[InIndex].Button.View() : std::string_view();
}

void Vehicle::UnlockAbility(const std::string_view InBuffId)
{
	for (const AbilityDef& CurrentDef : LockedAbilities)
	{
		if (CurrentDef.BuffId.View() == InBuffId)
		{
			AddAbility(CurrentDef);
		}
	}
}

void Vehicle::ImproveAbility(const std::string_view InBuffId, const float InCooldownScale)
{
	for (size_t Index = 0; Index < Abilities.Size(); ++Index)
	{
		if (AbilityDefs[Index].BuffId.View() == InBuffId)
		{
			AbilityDefs[Index].Cooldown *= InCooldownScale;
			AbilityDef Scaled{ AbilityDefs[Index] };
			Scaled.Cooldown *= Components.Difficulty.GetCooldownScale();
			Abilities[Index]->Configure(Scaled);
		}
	}
}

bool Vehicle::UseSecondaryAbility()
{
	for (size_t Index = 1; Index < Abilities.Size(); ++Index)
	{
		if (AbilityDefs[Index].Button.IsEmpty() && Abilities[Index]->GetReadiness() >= 1.0f && UseAbility(Index))
		{
			return true;
		}
	}
	return false;
}

bool Vehicle::Shoot()
{
	return UseAbility(0);
}

void Vehicle::SetTriggerHeld(const bool bInHeld)
{
	Components.Weapons.SetTriggerHeld(bInHeld);
}

bool Vehicle::IsTriggerHeld() const
{
	return Components.Weapons.IsTriggerHeld();
}

bool Vehicle::EnableAutoFire(const std::string_view InWeaponId)
{
	bool bFound{ false };
	for (WeaponDef& Weapon : Weapons)
	{
		if (Weapon.Id == InWeaponId)
		{
			Weapon.bAutoFire = true;
			bFound = true;
		}
	}
	return bFound;
}

bool Vehicle::CanAutoFire() const
{
	return !Weapons.IsEmpty() && GetActiveWeapon().bAutoFire;
}

bool Vehicle::Fire()
{
	if (!IsInWorld() || IsDestroying() || Weapons.IsEmpty() || Components.Weapons.IsReloading()
		|| !CanFireActiveWeapon())
	{
		return false;
	}
	if (IsTurning())
	{
		Components.Weapons.QueueShot();
		return false;
	}

	const WeaponDef& Weapon{ GetActiveWeapon() };
	if (!SpawnVolley(Weapon))
	{
		return false;
	}
	Components.Ammo.Spend(Weapon.bUsesAmmo);
	Components.Weapons.OnFired(GetActiveReloadTime());
	return true;
}

bool Vehicle::SpawnVolley(const WeaponDef& InWeapon)
{
	Components.Cover.OnShot();
	const model::Vec2f& CurrentDirection{ GetDirection() };
	if (!InWeapon.bDropsBehind)
	{
		PlayRecoil(GetDirection());
	}
	const float Side{ InWeapon.bDropsBehind ? -MineBackFraction : 1.0f };
	const model::Vec2f Muzzle{ GetPosition() + CurrentDirection * (MuzzleDistance * Side) };
	const float Facing{ std::atan2(CurrentDirection.X, CurrentDirection.Y) * RadiansToDegrees };
	const int Pellets{ std::max(1, InWeapon.Pellets) };

	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ Muzzle.X, Muzzle.Y }));
	Overrides.InsertOrAssign("origin", model::JsonValue(model::Vec2f{ GetPosition().X, GetPosition().Y }));
	Overrides.InsertOrAssign("damage", model::JsonValue(GetShotDamage(InWeapon)));
	Overrides.InsertOrAssign("speed_scale", model::JsonValue(static_cast<double>(Components.Difficulty.GetBulletSpeedScale())));
	Overrides.InsertOrAssign("friendly_fire", model::JsonValue(Components.Difficulty.IsFriendlyFire()));
	Overrides.InsertOrAssign("friendly_fire_share", model::JsonValue(static_cast<double>(Components.Difficulty.GetFriendlyFireShare())));
	Overrides.InsertOrAssign("bullet_clash", model::JsonValue(Components.Difficulty.HasBulletClash()));
	Overrides.InsertOrAssign("team", model::JsonValue(GetTeam() == ETeam::Player ? "Player" : (GetTeam() == ETeam::Enemy ? "Enemy" : "Neutral")));
	Overrides.InsertOrAssign("abandoned", model::JsonValue(IsLeftByPlayer()));
	Overrides.InsertOrAssign("owner_seat", model::JsonValue(static_cast<int>(GetDamageSource().Seat)));
	if (InWeapon.bLobbed)
	{
		Overrides.InsertOrAssign("lob_distance", model::JsonValue(static_cast<double>(model::LobFlight::ChooseDistance(FindFoeAhead() - MuzzleDistance,
													 InWeapon.LobMinTiles * TileSize, InWeapon.LobMaxTiles * TileSize))));
	}

	bool bSpawned{ false };
	for (int Index = 0; Index < Pellets; ++Index)
	{
		const float Offset{ Pellets > 1 ? InWeapon.Spread * (static_cast<float>(Index) / (Pellets - 1) - 0.5f) : 0.0f };
		Overrides.InsertOrAssign("rotation", model::JsonValue(static_cast<double>(Facing + Offset)));
		auto CurrentBullet{ GameContext::Get<ObjectsFactory>().CreateBeside<PhysicsObject>(InWeapon.BulletConfig.View(), *this, Overrides) };
		if (CurrentBullet && HasBounds())
		{
			CurrentBullet->SetBounds(GetBounds());
		}
		bSpawned = bSpawned || CurrentBullet != nullptr;
	}
	if (bSpawned)
	{
		model::EffectStyle Flash;
		Flash.Width = InWeapon.FlashWidth;
		Flash.Length = InWeapon.FlashLength;
		Flash.Speed = InWeapon.FlashSpeed;
		Flash.Tint = InWeapon.FlashTint;
		Flash.Effect = InWeapon.FlashEffect;
		Flash.LightRadius = InWeapon.FlashLightRadius;
		Flash.LightIntensity = InWeapon.FlashLightIntensity;
		Flash.bLightColor = InWeapon.bFlashLightColor;
		Flash.LightColor = InWeapon.FlashLightColor;
		Flash.bFlare = InWeapon.bFlashFlare;
		Flash.Smoke = InWeapon.FlashSmoke;
		Flash.Delay = InWeapon.FlashSmokeDelay;
		const model::Vec2f FlashPoint{ GetVisualScreenPoint(Muzzle) };
		GetVisual()->PlayTankShot(FlashPoint, CurrentDirection, Flash);
		GameContext::Get<AudioManager>().Play(InWeapon.FireSound);
	}
	return bSpawned;
}

bool Vehicle::FireExtra(const WeaponDef& InWeapon)
{
	if (IsDestroying() || !IsInWorld())
	{
		return false;
	}
	return SpawnVolley(InWeapon);
}

float Vehicle::FindFoeAhead() const
{
	const auto Origin{ GetPosition() };
	const auto Ahead{ GetDirection() };
	float Nearest{ 0.0f };
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InOther)
		{
		if (&InOther == this || InOther.IsDestroying() || !InOther.IsInWorld()
			|| InOther.GetTeam() == GetTeam() || InOther.GetTeam() == ETeam::Neutral)
		{
			return;
		}
		const auto Offset{ InOther.GetPosition() - Origin };
		const float Along{ Offset.Dot(Ahead) };
		if (Along > 0.0f && std::fabs(Offset.Cross(Ahead)) <= TileSize && (Nearest <= 0.0f || Along < Nearest))
		{
			Nearest = Along;
		} });
	return Nearest;
}

void Vehicle::UpdateBurst(const float InDelta)
{
	if (!Components.Weapons.IsBurstDue(InDelta, IsTurning(), !IsDestroying() && IsInWorld()))
	{
		return;
	}
	SpawnVolley(Weapons[Components.Weapons.GetBurstGun()]);
	Components.Weapons.BurstFired();
}

bool Vehicle::UnlockWeapon(const std::string_view InWeaponId)
{
	const auto Found = std::find_if(LockedWeapons.begin(), LockedWeapons.end(), [InWeaponId](const WeaponDef& InWeapon)
		{ return InWeapon.Id == InWeaponId; });
	if (Found == LockedWeapons.end())
	{
		return false;
	}
	Weapons.PushBack(*Found);
	Components.Weapons.Add(TimingOf(*Found));
	LockedWeapons.Erase(Found);
	return true;
}

void Vehicle::AddAmmo(const int InAmount)
{
	Components.Ammo.Add(InAmount, GetMaxAmmo());
}

void Vehicle::SetAmmo(const int InAmount)
{
	Components.Ammo.Set(InAmount, GetMaxAmmo());
}

int Vehicle::GetAmmo() const
{
	return Components.Ammo.GetCount();
}

int Vehicle::GetMaxAmmo() const
{
	return Components.Ammo.IsUnlimited() ? -1 : Components.Stats.GetInt(model::StatType::MaxAmmo);
}

bool Vehicle::HasUnlimitedAmmo() const
{
	return Components.Ammo.IsUnlimited();
}

int Vehicle::GetArmor() const
{
	return Components.Stats.GetInt(model::StatType::Armor);
}

size_t Vehicle::GetWeaponCount() const
{
	return Weapons.Size();
}

const WeaponDef& Vehicle::GetActiveWeapon() const
{
	static const WeaponDef None;
	return Weapons.IsEmpty() ? None : Weapons[Components.Weapons.GetActive()];
}

size_t Vehicle::GetActiveWeaponIndex() const
{
	return Components.Weapons.GetActive();
}

bool Vehicle::SwitchWeapon()
{
	if (!Components.Weapons.SelectNext())
	{
		return false;
	}
	ShowWeaponTurret();
	return true;
}

bool Vehicle::SelectWeapon(const size_t InIndex)
{
	if (!Components.Weapons.Select(InIndex))
	{
		return false;
	}
	ShowWeaponTurret();
	return true;
}

void Vehicle::ShowWeaponTurret()
{
	GetAttachments().Add({ "turret", "turret", "pivot", std::string(GetTexturePath().View()), std::string(GetActiveWeapon().Id.View()), true });
}

bool Vehicle::CanFireActiveWeapon() const
{
	return Components.Ammo.CanFire(GetActiveWeapon().bUsesAmmo);
}

float Vehicle::GetActiveReloadTime() const
{
	const float Own{ GetActiveWeapon().ReloadTime };
	return (Own > 0.0f ? Own : Components.Stats.Get(model::StatType::ReloadTime)) * GetActiveWeapon().ReloadScale * Components.Difficulty.GetReloadScale();
}

FPersistentString Vehicle::GetDropTable() const
{
	return Components.Rewards.GetDropTable();
}

FPersistentString Vehicle::GetSplitInto() const
{
	return Components.Rewards.GetSplitInto();
}

int Vehicle::GetSplitCount() const
{
	return Components.Rewards.GetSplitCount();
}

float Vehicle::GetSplitSpacingTiles() const
{
	return Components.Rewards.GetSplitSpacingTiles();
}

int Vehicle::GetShotDamage(const WeaponDef& InWeapon) const
{
	const int BaseDamage{ (InWeapon.Damage > 0 ? InWeapon.Damage : GetDamage()) + InWeapon.DamageBonus };
	return Components.Difficulty.ScaleDamage(BaseDamage);
}

float Vehicle::GetBulletSpeedScale() const
{
	return Components.Difficulty.GetBulletSpeedScale();
}

TankAi* Vehicle::GetAi() const
{
	return Ai.Get();
}

void Vehicle::ApplyDifficulty(const model::DifficultyDef& InMode)
{
	SetMaxHealth(static_cast<int>(std::lround(GetMaxHealth() * InMode.EnemyHealth)));
	Components.Difficulty.Apply(InMode);
	for (size_t Index = 0; Index < Abilities.Size(); ++Index)
	{
		AbilityDef Scaled{ AbilityDefs[Index] };
		Scaled.Cooldown *= Components.Difficulty.GetCooldownScale();
		Abilities[Index]->Configure(Scaled);
	}
	if (Ai)
	{
		Ai->ScaleBehaviour(InMode.AiThinkTime, InMode.AiFireRate, InMode.AiAimTolerance);
		Ai->ApplyFeatures(InMode.AiFeatures);
	}
}

bool Vehicle::ImproveWeapon(const std::string_view InWeaponId, const int InDamageBonus, const float InReloadScale)
{
	bool bFound{ false };
	for (TArray<WeaponDef>* const List : { &Weapons, &LockedWeapons })
	{
		for (WeaponDef& Weapon : *List)
		{
			if (Weapon.Id == InWeaponId)
			{
				Weapon.DamageBonus += InDamageBonus;
				Weapon.ReloadScale *= InReloadScale;
				bFound = true;
			}
		}
	}
	return bFound;
}

float Vehicle::GetReloadRemaining() const
{
	return Components.Weapons.GetReloadRemaining();
}

float Vehicle::GetReloadProgress() const
{
	const float CurrentReloadTime{ GetActiveReloadTime() };
	return CurrentReloadTime > 0.0f ? 1.0f - std::min(1.0f, GetReloadRemaining() / CurrentReloadTime) : 1.0f;
}

int Vehicle::GetDamage() const
{
	return Components.Stats.GetInt(model::StatType::Damage);
}

EEnemyType Vehicle::GetEnemyType() const
{
	return EnemyKind;
}

int Vehicle::GetScoreReward() const
{
	return Components.Rewards.GetScore();
}

int Vehicle::GetCoinReward() const
{
	return Components.Rewards.GetCoins();
}

DamageSource Vehicle::GetDamageSource() const
{
	return DamageSource(GetTeam(), IsLeftByPlayer(), Components.Driver.GetCreditedSeat());
}

void Vehicle::ApplyDamage(const int InDamage, const DamageSource InSource)
{
	if (InDamage <= 0)
	{
		return;
	}

	const model::ArmorOutcome Armor{ model::ResolveArmor(InDamage, GetArmor(), Components.Buffs.IsInvulnerable()) };
	GameContext::Get<AudioManager>().Play(Armor.bArmorAbsorbed ? ArmorSound : HitSound);
	if (Armor.bInvulnerable)
	{
		GetAttachments().Pulse("shield");
		return;
	}
	MovableObject::ApplyDamage(Armor.Damage, InSource);
}

void Vehicle::ApplyDamageFrom(const int InDamage, const DamageSource InSource, const model::Vec2f& InShotDirection)
{
	const model::TankHitOutcome Hit{ model::ResolveTankHit({ GetDirection(), { InShotDirection.X, InShotDirection.Y }, InDamage, bFrontalShield, RearDamageScale, GetArmor(), Components.Buffs.IsInvulnerable() }) };
	const model::ShotSide Side{ Hit.Side };
	if (Hit.bBlockedByShield)
	{
		GameContext::Get<AudioManager>().Play(ArmorSound);
		GetAttachments().Pulse("shield");
		return;
	}
	events::Report("tank.hit");
	events::Report(Side == model::ShotSide::Front ? "tank.hit.front" : Side == model::ShotSide::Back ? "tank.hit.back"
																									 : "tank.hit.side");
	if (GetTeam() == ETeam::Player)
	{
		events::Report("player.hit");
	}
	const int HealthBefore{ GetHealth() };
	ApplyDamage(Hit.ScaledDamage, InSource);
	if (GetHealth() < HealthBefore)
	{
		if (GetVisual())
		{
			GetVisual()->PlayTankHit(InShotDirection);
		}
		if (Side == model::ShotSide::Side)
		{
			OnSideHit(HealthBefore - GetHealth());
			RefreshStats();
		}
	}
}

bool Vehicle::HasFrontalShield() const
{
	return bFrontalShield;
}

void Vehicle::OnCommandReceived(const GameCommand& InCommand)
{
	Control(InCommand.GetType());
}

bool Vehicle::Control(const ECommandType InCommand)
{
	if (Components.Driver.IsFrozen())
	{
		return false;
	}
	bool bDidSomething{ false };
	// A shot asked for while turning only queues: nothing is fired, yet the recording needs it.
	const bool bWasQueued{ Components.Weapons.IsShotQueued() };
	switch (InCommand)
	{
	case ECommandType::Shoot:
		bDidSomething = Shoot();
		break;
	case ECommandType::StartFiring:
		bDidSomething = !Components.Weapons.IsTriggerHeld();
		SetTriggerHeld(true);
		bDidSomething = Shoot() || bDidSomething;
		break;
	case ECommandType::StopFiring:
		bDidSomething = Components.Weapons.IsTriggerHeld();
		SetTriggerHeld(false);
		break;
	case ECommandType::UseAbility:
		bDidSomething = UseSecondaryAbility();
		break;
	case ECommandType::SwitchWeapon:
		bDidSomething = SwitchWeapon();
		break;
	case ECommandType::SlowMotion:
		bDidSomething = UseButtonAbility("slow_motion");
		break;
	default:
	{
		const std::uint64_t Before{ GetControlStateKey() };
		MovableObject::OnCommandReceived(GameCommand(InCommand));
		bDidSomething = GetControlStateKey() != Before;
		break;
	}
	}
	if ((bDidSomething || Components.Weapons.IsShotQueued() != bWasQueued) && ControlListener)
	{
		ControlListener(InCommand);
	}
	return bDidSomething;
}

bool Vehicle::CannotCrossGroundAt(const model::Vec2f& InPosition) const
{
	const model::GroundEffect Effect{ GameContext::Get<GroundManager>().GetEffectAt(InPosition.X, InPosition.Y) };
	return Effect.bBlocksMovement && !Components.Buffs.Has(Effect.PassBuff.View());
}

bool Vehicle::IsBlockedByGround(const model::Vec2f& InPosition) const
{
	const model::Vec2f Current{ IsInWorld() ? GetPosition() : InPosition };
	return CannotCrossGroundAt(InPosition) && !CannotCrossGroundAt(Current);
}

void Vehicle::UpdateGround()
{
	const model::Vec2f Position{ IsInWorld() ? GetPosition() : model::Vec2f() };
	const model::GroundEffect Effect{ GameContext::Get<GroundManager>().GetEffectAt(Position.X, Position.Y) };
	bOnMarklessGround = !Effect.bLeavesMarks;
	if (Effect.SpeedScale != GroundSpeedScale)
	{
		GroundSpeedScale = Effect.SpeedScale;
		RefreshStats();
	}
	Components.Cover.SetGround(Effect.ConcealSightTiles, Effect.ConcealOpacity, Effect.ConcealRevealTime);
}

void Vehicle::UpdateComponents(const float InDelta)
{
	Components.Tick(InDelta);
	if (!IsInWorld() || !Components.Cover.ConsumeChange())
	{
		return;
	}
	Components.Describe(GetAttachments());
	SetVisualOpacity(Components.Cover.GetOpacity());
}

void Vehicle::Update(const float InDelta)
{
	if (Components.Driver.IsFrozen())
	{
		if (GetVisual())
		{
			GetAttachments().Pulse("light");
			GetVisual()->RefreshTankLook();
		}
		return;
	}

	MovableObject::Update(InDelta);
	GetAttachments().Pulse("shadow");
	GetAttachments().Pulse("tilt");
	GetAttachments().Pulse("light");
	UpdateGround();
	UpdateComponents(InDelta);

	UpdateBurst(InDelta);
	UpdatePhases();
	for (auto& CurrentAbility : Abilities)
	{
		CurrentAbility->Update(*this, InDelta);
	}
	if (Components.Weapons.IsTriggerHeld() && CanAutoFire())
	{
		Shoot();
	}
	if (Components.Buffs.Update(InDelta))
	{
		RefreshStats();
	}
	if (Ai && !Components.Driver.IsAiSuspended())
	{
		Ai->Update(InDelta);
	}
	if (BotBrain && !Components.Driver.IsAiSuspended())
	{
		BotBrain->Update(InDelta);
	}
	if (GetVisual())
	{
		GetVisual()->RefreshTankLook();
	}
}

void Vehicle::SetFriendlyFire(const bool bInFriendlyFire)
{
	Components.Difficulty.SetFriendlyFire(bInFriendlyFire);
}

void Vehicle::SetBulletClash(const bool bInClash)
{
	Components.Difficulty.SetBulletClash(bInClash);
}

void Vehicle::OnSideHit(const int InHealthLost)
{
	const BuffCatalog& Catalog{ GameContext::Get<BuffCatalog>() };
	if (const model::BuffDef* const Slow = Catalog.Find("side_hit_slow"))
	{
		Components.Buffs.Add(*Slow);
	}
	const model::BuffDef* const Stop = Catalog.Find("side_hit_stop");
	if (Stop && SideLoss.Add(InHealthLost, GetMaxHealth(), Stop->StopLossShare))
	{
		Components.Buffs.Add(*Stop);
	}
}

bool Vehicle::IsImmobilized() const
{
	return Components.Buffs.Has("side_hit_stop");
}

bool Vehicle::IsPushable() const
{
	return Components.Buffs.Has("side_hit_slow") || IsImmobilized();
}

bool Vehicle::PushAhead(const float InStep)
{
	const model::Vec2f Next{ GetPosition() + GetDirection() * InStep };
	const model::RectF Box{ GetCollisionRectAt(Next) };
	const float Radius{ GetBodyRadius(Box) };
	const FVehicleHandle Target{ GameContext::Get<ObjectsFactory>().FindObjectIf<Vehicle>([this, &Next, Radius](Vehicle& InTank)
		{ return &InTank != this && !InTank.IsDestroying() && !InTank.IsPassable() && InTank.IsInWorld() && InTank.IsPushable() && InTank.BlocksCircle(Next, Radius)
				 && model::collision::IsSideRam(GetDirection(), InTank.GetDirection(), InTank.GetPosition() - GetPosition()); }) };
	if (!Target)
	{
		return false;
	}
	const model::Vec2f Shove{ GetDirection() * (InStep * PushSpeedShare) };
	const model::Vec2f TargetStart{ Target->GetPosition() };
	if (!Target->CanMoveTo(TargetStart + Shove))
	{
		return false;
	}
	Target->SetPosition(TargetStart + Shove);
	if (!CanMoveTo(GetPosition() + Shove))
	{
		Target->SetPosition(TargetStart);
		return false;
	}
	SetPosition(GetPosition() + Shove);
	return true;
}

void Vehicle::SetFrozen(const bool bInFrozen)
{
	Components.Driver.SetFrozen(bInFrozen);
	if (bInFrozen)
	{
		MovableObject::OnCommandReceived(GameCommand(ECommandType::Stop));
		StopUpdating();
	}
	else
	{
		StartUpdating();
	}
}

void Vehicle::SetBotDriven(const model::ResourceId& InPreset)
{
	BotBrain.Reset(InPreset.IsValid() ? new PlayerBot(*this, InPreset) : nullptr);
}

void Vehicle::SetAiSuspended(const bool bInSuspended)
{
	Components.Driver.SetAiSuspended(bInSuspended);
}

bool Vehicle::IsAiSuspended() const
{
	return Components.Driver.IsAiSuspended();
}

void Vehicle::OnTurnFinished()
{
	MovableObject::OnTurnFinished();
	if (Components.Weapons.TakeQueuedShot())
	{
		Shoot();
	}
}

bool Vehicle::IsShotQueued() const
{
	return Components.Weapons.IsShotQueued();
}

void Vehicle::OnBlocked()
{
	MovableObject::OnBlocked();
	if (Ai && !Components.Driver.IsAiSuspended())
	{
		Ai->OnBlocked();
	}
}

void Vehicle::LeaveWreck()
{
	// The more the last hit overshot, the less of the wreck is left to shoot through.
	const model::IConfigNode& Corpse{ config_refs::GetConfig(ids::configs::TankCorpse) };
	const int FullHealth{ std::max(1, Corpse.GetValueOr("corpse_health", 3)) };
	const float Limit{ std::max(0.01f, Corpse.GetValueOr("overkill_share", 1.0f)) * std::max(1, GetMaxHealth()) };
	const float Left{ 1.0f - std::min(1.0f, GetLastOverkill() / Limit) };
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(GetPosition()));
	Overrides.InsertOrAssign("cell_health", model::JsonValue(std::max(1, static_cast<int>(std::lround(FullHealth * Left)))));
	const FPersistentString Config{ config_refs::ResolveId(ids::configs::TankWreck) };
	const THandle<Wall> Wreck{ GameContext::Get<ObjectsFactory>().CreateBeside<Wall>(Config.View(), *this, Overrides) };
	GetVisual()->PlayTankDestroyed(Wreck ? Wreck->GetVisual() : nullptr);
	if (Wreck)
	{
		// The wreck's view took the tank's frame and scale after it was attached: its collision follows what is shown.
		Wreck->RefreshVisualMetrics();
		Wreck->Redraw();
	}
}

void Vehicle::OnKilled()
{
	GetAttachments().SetActive("shadow", false);
	if (GetVisual())
	{
		PlayEffect("explosion_tank", GetPosition());
		LeaveWreck();
	}
	GameContext::Get<AudioManager>().Play(ExplodeSound);
}

} // namespace game
