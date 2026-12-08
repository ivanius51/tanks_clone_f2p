#include "game/components/Ability.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "view/cocos/fx/Effects.h"
#include "game/ObjectsFactory.h"
#include "game/components/Buff.h"
#include "game/components/Weapon.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "model/combat/ChargeState.h"
#include "model/ai/CloakCycle.h"
#include "model/combat/Cooldown.h"
#include "model/combat/DropTimer.h"
#include "model/base/Log.h"
#include "model/base/SimulationClock.h"
#include "model/ai/RepairPicker.h"
#include "services/AudioManager.h"
#include "ui/CocosConvert.h"
#include "templates/TContainers.h"

namespace game
{

double Ability::Now()
{
	return GameContext::Get<model::SimulationClock>().GetNow();
}

void Ability::Configure(const AbilityDef& /*InDef*/)
{
}

void Ability::Update(Vehicle& /*InOwner*/, float /*InDelta*/)
{
}

float Ability::GetReadiness() const
{
	return 1.0f;
}

float Ability::GetCooldownRemaining() const
{
	return 0.0f;
}

std::string Ability::GetIconFrame() const
{
	return "icon_shoot";
}

cocos2d::Color3B Ability::GetIconColor() const
{
	return cocos2d::Color3B::WHITE;
}

namespace
{

	// Fires a bullet. Ammo and reloading belong to the tank itself.
	class ShootAbility : public Ability
	{
	public:
		bool Activate(Vehicle& InOwner) override
		{
			Owner = &InOwner;
			return InOwner.Fire();
		}

		float GetReadiness() const override
		{
			return Owner ? Owner->GetReloadProgress() : 1.0f;
		}

		float GetCooldownRemaining() const override
		{
			return Owner ? Owner->GetReloadRemaining() : 0.0f;
		}

		std::string GetTitleKey() const override
		{
			return Owner ? std::string(Owner->GetActiveWeapon().NameKey.View()) : std::string("ABILITY_SHOOT");
		}

		std::string GetIconFrame() const override
		{
			return Owner ? std::string(Owner->GetActiveWeapon().Icon.View()) : Ability::GetIconFrame();
		}

		void Update(Vehicle& InOwner, float) override
		{
			Owner = &InOwner;
		}

	private:
		const Vehicle* Owner = nullptr;
	};

	// Gives the tank a buff from the catalog, then needs time to recharge.
	class BuffAbility : public Ability
	{
	public:
		void Configure(const AbilityDef& InDef) override
		{
			BuffId = InDef.BuffId.View();
			Cooldown = InDef.Cooldown;
			ActivateSound = InDef.ActivateSound;
		}

		bool Activate(Vehicle& InOwner) override
		{
			const BuffDef* Buff = GameContext::Get<BuffCatalog>().Find(BuffId);
			if (!Timer.IsReady(Now()) || !Buff)
			{
				return false;
			}

			InOwner.GetBuffs().Add(*Buff);
			InOwner.RefreshStats();
			Timer.Start(Now(), Cooldown);
			GameContext::Get<AudioManager>().Play(ActivateSound);
			return true;
		}

		float GetReadiness() const override
		{
			return Timer.GetReadiness(Now());
		}

		float GetCooldownRemaining() const override
		{
			return Timer.GetRemaining(Now());
		}

		std::string GetIconFrame() const override
		{
			const BuffDef* Buff = GameContext::Get<BuffCatalog>().Find(BuffId);
			return Buff ? std::string(Buff->Icon.View()) : Ability::GetIconFrame();
		}

		cocos2d::Color3B GetIconColor() const override
		{
			const BuffDef* Buff = GameContext::Get<BuffCatalog>().Find(BuffId);
			return Buff ? view::cocos::ToCocos3B(Buff->IconColor) : cocos2d::Color3B::WHITE;
		}

		std::string GetTitleKey() const override
		{
			const BuffDef* Buff = GameContext::Get<BuffCatalog>().Find(BuffId);
			return Buff ? std::string(Buff->NameKey.View()) : BuffId;
		}

	private:
		std::string BuffId;
		float Cooldown = 10.0f;
		model::Cooldown Timer;
		model::ResourceId ActivateSound;
	};

	// Rams straight ahead at an enemy in line, hurts the tank it hits, then stands stunned. The AI is paused meanwhile.
	class ChargeAbility : public Ability
	{
	public:
		void Configure(const AbilityDef& InDef) override
		{
			Def = InDef;
			State.Configure(InDef.Duration, InDef.StunTime, InDef.Cooldown);
		}

		void Update(Vehicle& InOwner, const float InDelta) override
		{
			const bool bWasCharging = State.IsCharging();
			State.Update(InDelta);
			if (State.GetPhase() == model::ChargeState::Phase::Ready && HasTargetAhead(InOwner))
			{
				Activate(InOwner);
			}
			if (State.IsCharging())
			{
				UpdateCharge(InOwner);
			}
			if (bWasCharging && !State.IsCharging())
			{
				BeginStun(InOwner);
			}
			if (!State.IsCharging() && !State.IsStunned() && InOwner.IsAiSuspended())
			{
				InOwner.SetAiSuspended(false);
			}
		}

		bool Activate(Vehicle& InOwner) override
		{
			if (InOwner.IsTurning() || !State.Start())
			{
				return false;
			}
			AddBuff(InOwner, Def.BuffId);
			InOwner.SetAiSuspended(true);
			InOwner.Move();
			GameContext::Get<AudioManager>().Play(Def.ActivateSound);
			return true;
		}

		float GetReadiness() const override
		{
			return State.GetReadiness();
		}

		float GetCooldownRemaining() const override
		{
			return State.GetRemaining();
		}

		std::string GetTitleKey() const override
		{
			return "ABILITY_CHARGE";
		}

		std::string GetIconFrame() const override
		{
			return "icon_speed";
		}

	private:
		static constexpr float ContactProbe = 6.0f;
		static constexpr float LineHalfWidthTiles = 0.5f;

		static void AddBuff(Vehicle& InOwner, const FPersistentString InId)
		{
			if (const BuffDef* Buff = GameContext::Get<BuffCatalog>().Find(InId.View()))
			{
				InOwner.GetBuffs().Add(*Buff);
				InOwner.RefreshStats();
			}
		}

		static bool IsFoe(const Vehicle& InOwner, const Vehicle& InOther)
		{
			return &InOther != &InOwner && !InOther.IsDestroying() && InOther.GetVisual()
				   && InOther.GetTeam() != InOwner.GetTeam() && InOther.GetTeam() != ETeam::Neutral;
		}

		bool HasTargetAhead(const Vehicle& InOwner) const
		{
			if (!InOwner.GetVisual() || InOwner.IsTurning())
			{
				return false;
			}
			const auto Origin = InOwner.GetPosition();
			const auto Ahead = InOwner.GetDirection();
			bool bFound = false;
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InOther)
			{
				if (bFound || !IsFoe(InOwner, InOther))
				{
					return;
				}
				const auto Offset = InOther.GetPosition() - Origin;
				const float Along = Offset.Dot(Ahead);
				const float Across = std::fabs(Offset.Cross(Ahead));
				bFound = Along > 0.0f && Along <= Def.RangeTiles * TileSize && Across <= LineHalfWidthTiles * TileSize; 
			});
			return bFound;
		}

		void UpdateCharge(Vehicle& InOwner)
		{
			if (!InOwner.IsRunning())
			{
				InOwner.Move();
			}
			const auto Probe = InOwner.GetCollisionRectAt(InOwner.GetPosition() + InOwner.GetDirection() * ContactProbe);
			Vehicle* Victim = nullptr;
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InOther)
			{
				if (!Victim && IsFoe(InOwner, InOther) && Probe.Intersects(InOther.GetCollisionRect()))
				{
					Victim = &InOther;
				} 
			});
			if (Victim)
			{
				Victim->ApplyDamage(Def.ContactDamage, InOwner.GetTeam());
				State.Hit();
			}
			else if (InOwner.IsBlocked())
			{
				State.Hit();
			}
		}

		void BeginStun(Vehicle& InOwner)
		{
			InOwner.GetBuffs().Remove(Def.BuffId.View());
			AddBuff(InOwner, Def.StunBuffId);
			InOwner.RefreshStats();
			InOwner.Stop();
		}

		AbilityDef Def;
		model::ChargeState State;
	};

	// Every cooldown fixes the most hurt allies near the owner; it works by itself, without a command.
	class RepairAbility : public Ability
	{
	public:
		void Configure(const AbilityDef& InDef) override
		{
			Def = InDef;
			Timer.Start(Now(), Def.Cooldown);
		}

		void Update(Vehicle& InOwner, [[maybe_unused]] const float InDelta) override
		{
			if (Timer.IsReady(Now()))
			{
				Activate(InOwner);
			}
		}

		bool Activate(Vehicle& InOwner) override
		{
			if (!Timer.IsReady(Now()) || !InOwner.GetVisual() || InOwner.IsDestroying())
			{
				return false;
			}
			const auto Origin = InOwner.GetPosition();
			TArray<Vehicle*> Allies;
			TArray<model::RepairCandidate> Candidates;
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InOther)
				{
			if (&InOther != &InOwner && !InOther.IsDestroying() && InOther.GetVisual() && InOther.GetTeam() == InOwner.GetTeam())
			{
				Allies.PushBack(&InOther);
				Candidates.PushBack({ InOther.GetHealth(), InOther.GetMaxHealth(), InOther.GetPosition().DistanceTo(Origin) });
			} });
			const TArray<int> Picked = model::RepairPicker::Pick(Candidates, Def.RangeTiles * TileSize, Def.MaxTargets);
			if (Picked.IsEmpty())
			{
				return false;
			}
			for (const int Index : Picked)
			{
				Allies[Index]->Heal(Def.HealAmount);
				Allies[Index]->PlayRepairPulse(Allies[Index]->GetPosition());
			}
			Timer.Start(Now(), Def.Cooldown);
			GameContext::Get<AudioManager>().Play(Def.ActivateSound);
			return true;
		}

		float GetReadiness() const override
		{
			return Timer.GetReadiness(Now());
		}

		float GetCooldownRemaining() const override
		{
			return Timer.GetRemaining(Now());
		}

		std::string GetTitleKey() const override
		{
			return "ABILITY_REPAIR";
		}

	private:
		AbilityDef Def;
		model::Cooldown Timer;
	};

	// Leaves a mine behind every few seconds of driving; it works by itself, without a command.
	class LayMineAbility : public Ability
	{
	public:
		static constexpr float MineSpacing = 96.0f;

		void Configure(const AbilityDef& InDef) override
		{
			Mine.Id = FPersistentString{ "laid_mine" };
			Mine.BulletConfig = FPersistentString{ InDef.BulletConfig };
			Mine.Damage = InDef.ShotDamage;
			Mine.bDropsBehind = true;
			Mine.bFlashFlare = false;
			Mine.FlashEffect = FPersistentString{ "mine_smoke" };
			Timer.Configure(InDef.Cooldown);
		}

		void Update(Vehicle& InOwner, const float InDelta) override
		{
			if (Timer.Update(InDelta, InOwner.IsRunning() && !InOwner.IsTurning()))
			{
				Activate(InOwner);
			}
		}

		bool Activate(Vehicle& InOwner) override
		{
			if (Mine.BulletConfig.IsEmpty())
			{
				return false;
			}
			// No second mine on top of an earlier one: the layer waits until it has driven on.
			const cocos2d::Vec2 Behind = view::cocos::ToCocos(InOwner.GetPosition() - InOwner.GetDirection() * (TileSize * 0.21f));
			bool bCrowded = false;
			GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
				{
				bCrowded = bCrowded || (!InBullet.IsDestroying() && InBullet.GetVelocity().isZero()
					&& view::cocos::ToCocos(InBullet.GetPosition()).distance(Behind) < MineSpacing); });
			return !bCrowded && InOwner.FireExtra(Mine);
		}

		float GetReadiness() const override
		{
			return Timer.GetReadiness();
		}

		float GetCooldownRemaining() const override
		{
			return Timer.GetRemaining();
		}

		std::string GetTitleKey() const override
		{
			return "ABILITY_LAY_MINE";
		}

	private:
		WeaponDef Mine;
		model::DropTimer Timer;
	};

	// Fades the tank out of sight and back, over and over; a hit shows it at once. Works by itself.
	class CloakAbility : public Ability
	{
	public:
		void Configure(const AbilityDef& InDef) override
		{
			Cycle.Configure(InDef.Duration, InDef.Cooldown, InDef.FadeTime, InDef.HiddenOpacity);
			ActivateSound = InDef.ActivateSound;
		}

		void Update(Vehicle& InOwner, const float InDelta) override
		{
			if (!InOwner.GetVisual())
			{
				return;
			}
			if (LastHealth >= 0 && InOwner.GetHealth() < LastHealth)
			{
				Cycle.Reveal();
			}
			LastHealth = InOwner.GetHealth();
			const bool bWasHidden = Cycle.IsHidden();
			Cycle.Update(InDelta);
			if (Cycle.IsHidden() && !bWasHidden)
			{
				GameContext::Get<AudioManager>().Play(ActivateSound);
			}
			InOwner.SetVisualOpacity(Cycle.GetOpacity());
		}

		bool Activate(Vehicle&) override
		{
			return false;
		}

		float GetReadiness() const override
		{
			return Cycle.IsHidden() ? 1.0f : 0.0f;
		}

		std::string GetTitleKey() const override
		{
			return "ABILITY_CLOAK";
		}

	private:
		model::CloakCycle Cycle;
		model::ResourceId ActivateSound;
		int LastHealth = -1;
	};

	template <typename T>
	TUniquePtr<Ability> Make()
	{
		return TUniquePtr<Ability>(new T());
	}

	struct AbilityEntry
	{
		const char* TypeName;
		TUniquePtr<Ability> (*Create)();
	};

	// The one place that lists the ability types.
	const std::array<AbilityEntry, 6> Abilities = { { { "Shoot", &Make<ShootAbility> },
		{ "Buff", &Make<BuffAbility> },
		{ "Charge", &Make<ChargeAbility> },
		{ "Repair", &Make<RepairAbility> },
		{ "LayMine", &Make<LayMineAbility> },
		{ "Cloak", &Make<CloakAbility> } } };

} // namespace

TUniquePtr<Ability> CreateAbility(const std::string_view InType)
{
	for (const auto& CurrentEntry : Abilities)
	{
		if (InType == CurrentEntry.TypeName)
		{
			return CurrentEntry.Create();
		}
	}
	model::Log::Error("Ability: unknown type %.*s", static_cast<int>(InType.size()), InType.data());
	return nullptr;
}

} // namespace game
