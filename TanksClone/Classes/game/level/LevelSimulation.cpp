#include "game/level/LevelSimulation.h"

#include <cmath>

#include "core/GameContext.h"
#include "core/GameConstants.h"
#include "core/ResourceIds.h"
#include "model/base/Log.h"
#include "model/combat/GameEvents.h"
#include "services/ConfigRefs.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "game/control/PlayerInputController.h"
#include "game/objects/Vehicle.h"
#include "services/MusicManager.h"
#include "services/ResourceManager.h"
#include "services/StringsManager.h"
#include "services/UpgradeManager.h"
#include "services/TankCondition.h"
#include "core/GameSession.h"
#include "game/level/BattleDirector.h"
#include "model/combat/LevelOutcome.h"
#include "model/progression/DifficultyBook.h"
#include "model/base/ConfigNode.h"
#include "model/base/ResourceId.h"

namespace game
{
void LevelSimulation::Start(StartInfo InInfo)
{
	Info = std::move(InInfo);
	// Calls made before this level (the log lives as long as the process in headless runs) are not this level's.
	AllyCallsSeen = GameContext::Get<model::GameEvents>().GetCount("ally.called");
	Info.Director->LoadDrops();
	Spawner.Reset(new EnemySpawner(Info.World, Info.Playfield, *Info.Level, *Info.EnemySpawns));
	Spawner->OnSpawned = [this](Vehicle& InEnemy)
	{
		Info.Director->SetUpEnemy(InEnemy, true);
	};
	if (!Info.Level->Script.IsEmpty())
	{
		Script = MakeUnique<SceneScript>(Info.Level->Script, Info.Level->GetRowCount(), [this](const std::string& InText)
			{ Info.ShowBanner(GameContext::Get<StringsManager>().GetString(InText)); });
		Script->SetCounterSource([this](const std::string& InName)
			{
					const model::GameSession& Session{ *Info.Session };
					const TMap<FPersistentString, int> Counters{ { "kills", Session.Kills }, { "defeated", Session.Defeated }, { "pickups", Session.DropsPicked }, { "wave", Session.WaveNumber } };
					auto* const Found = Counters.Find(InName);
					return Found ? *Found : 0; });
		Script->SetInputLockHandler([](const bool bInLocked)
			{ GameContext::Get<PlayerInputController>().SetLocked(bInLocked); });
		Script->SetPlayerSource([this]() -> const Vehicle*
			{ return Info.GetPlayer(); });
		Script->SetEndLevelHandler([this](const bool bInWon)
			{ Info.EndLevel(bInWon); });
	}
	Spawner->OnWaveStarted = [this](const int InWave, const int InWaveCount)
	{
		Info.Session->WaveNumber = InWave;
		Info.Session->WaveCount = InWaveCount;
		if (InWaveCount > 1 && InWave == InWaveCount)
		{
			GameContext::Get<MusicManager>().Request(model::MusicMood::Intense);
		}
		if (InWaveCount > 1)
		{
			Info.ShowBanner(GameContext::Get<StringsManager>().GetString("WAVE_WORD") + " " + std::to_string(InWave) + "/" + std::to_string(InWaveCount));
		}
	};
}

void LevelSimulation::ApplyLoadout(Vehicle& InTank, const model::SeatLoadout& InLoadout)
{
	GameContext::Get<UpgradeManager>().ApplyTo(InTank, InLoadout.Upgrades);
	if (InLoadout.DamageSteps > 0)
	{
		const model::DeathPenalty Penalty{ TankCondition::LoadPenalty() };
		model::BuffDef Damage;
		Damage.Id = FPersistentString{ "damage_penalty" };
		Damage.Duration = -1.0f;
		model::StatModifier Health;
		Health.Stat = model::StatType::MaxHealth;
		Health.Mul = Penalty.GetHealthShare(InLoadout.DamageSteps);
		Damage.Modifiers.PushBack(Health);
		model::StatModifier Ammo;
		Ammo.Stat = model::StatType::MaxAmmo;
		Ammo.Mul = Penalty.GetAmmoShare(InLoadout.DamageSteps);
		Damage.Modifiers.PushBack(Ammo);
		InTank.GetBuffs().Add(Damage);
		InTank.RefreshStats();
		InTank.RestoreFull();
	}
	InTank.SetColors(InLoadout.Colors);
}

Vehicle* LevelSimulation::SpawnPlayer(const ports::FViewLayer InWorld, const model::RectF& InBounds, const model::Vec2f& InPosition, const model::SeatLoadout& InLoadout)
{
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(InPosition));
	const std::string_view Path{ GameContext::Get<ResourceManager>().ResolvePath(ids::configs::PlayerTank, model::ResourceKind::Config).View() };
	auto NewPlayer{ GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(Path, InWorld, Overrides) };
	if (!NewPlayer)
	{
		model::Log::Error("LevelSimulation: could not create the player tank");
		return nullptr;
	}
	NewPlayer->SetBounds(InBounds);
	NewPlayer->SetSeat(0);
	ApplyLoadout(*NewPlayer, InLoadout);
	return NewPlayer.Get();
}

Vehicle* LevelSimulation::SpawnAlly(const ports::FViewLayer InWorld, const model::RectF& InBounds, const model::Vec2f& InPosition)
{
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(InPosition));
	const std::string_view Path{ GameContext::Get<ResourceManager>().ResolvePath(ids::configs::AllyTank, model::ResourceKind::Config).View() };
	auto NewAlly{ GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(Path, InWorld, Overrides) };
	if (!NewAlly)
	{
		model::Log::Error("LevelSimulation: could not create the ally tank");
		return nullptr;
	}
	NewAlly->SetBounds(InBounds);
	return NewAlly.Get();
}

void LevelSimulation::BeginFrame()
{
	GameContext::Get<PhysicsManager>().BeginFrame();
}

float LevelSimulation::GetWorldScale() const
{
	return GameContext::Get<ObjectsFactory>().GetWorldTimeScale();
}

void LevelSimulation::UpdateObjects(const float InDelta)
{
	GameContext::Get<ObjectsFactory>().UpdateAll(InDelta);
}

bool LevelSimulation::FindSpotBesidePlayer(model::Vec2f& OutPoint) const
{
	const Vehicle* Player{ Info.GetPlayer ? Info.GetPlayer() : nullptr };
	// With the main player down, a newcomer or an ally comes in beside a human who still plays.
	for (std::size_t Slot = 1; !Player && Slot < model::MaxPlayerSlots; ++Slot)
	{
		const Vehicle* const Other = GameContext::GetPlayer(Slot);
		if (Other && !Other->IsDestroying() && !Other->IsBotDriven())
		{
			Player = Other;
		}
	}
	if (!Player)
	{
		return false;
	}
	for (const model::Vec2f Step : { model::Vec2f(1.0f, 0.0f), model::Vec2f(-1.0f, 0.0f), model::Vec2f(0.0f, 1.0f), model::Vec2f(0.0f, -1.0f), model::Vec2f(1.0f, 1.0f), model::Vec2f(-1.0f, 1.0f), model::Vec2f(1.0f, -1.0f), model::Vec2f(-1.0f, -1.0f) })
	{
		const model::Vec2f Point{ Player->GetPosition() + Step * TileSize };
		if (Info.Playfield.Contains(Point) && EnemySpawner::IsPointFree(Point))
		{
			OutPoint = Point;
			return true;
		}
	}
	return false;
}

void LevelSimulation::UpdateAllyCalls()
{
	const int Calls{ GameContext::Get<model::GameEvents>().GetCount("ally.called") };
	if (Calls <= AllyCallsSeen)
	{
		return;
	}
	// An ally who fights already is the answer to the call; a dying one is not.
	Vehicle* const Existing = GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(AllyName.View()).Get();
	if (Existing && !Existing->IsDestroying())
	{
		AllyCallsSeen = Calls;
		return;
	}
	// With no player, or no free tile beside the player, the call waits for the next frame.
	model::Vec2f Point;
	if (FindSpotBesidePlayer(Point))
	{
		GameContext::Get<ObjectsFactory>().PlaySpawnFlash(Info.World, Point);
		SpawnAlly(Info.World, Info.Playfield, Point);
		AllyCallsSeen = Calls;
	}
}

bool LevelSimulation::HasLiveHuman(const GameObjectState* const InExcept)
{
	for (std::size_t Slot = 0; Slot < model::MaxPlayerSlots; ++Slot)
	{
		const Vehicle* const Tank = GameContext::GetPlayer(Slot);
		if (Tank && static_cast<const GameObjectState*>(Tank) != InExcept && !Tank->IsDestroying() && !Tank->IsBotDriven())
		{
			return true;
		}
	}
	return false;
}

void LevelSimulation::SetRecordedSlot(const std::size_t InSlot, const bool bInTaken)
{
	if (InSlot > 0 && InSlot < model::MaxPlayerSlots)
	{
		bSlotPresent[InSlot] = bInTaken;
	}
}

void LevelSimulation::ControlSlot(const std::size_t InSlot, const model::ECommandType InCommand)
{
	Vehicle* const Tank = GameContext::GetPlayer(InSlot);
	if (Tank && !Tank->IsDestroying())
	{
		Tank->Control(InCommand);
	}
}

void LevelSimulation::UpdateSlotTanks()
{
	InputManager& Input{ GameContext::Get<InputManager>() };
	for (std::size_t Slot = 1; Slot < model::MaxPlayerSlots; ++Slot)
	{
		Vehicle* const Tank = GameContext::GetPlayer(Slot);
		const bool bLive{ Tank && !Tank->IsDestroying() };
		if (!bRecordedSlots)
		{
			// A pad lost before the level started gets no tank until it is back.
			const bool bTaken{ Input.IsSlotTaken(Slot) && (bSlotSpawned[Slot] || !Input.IsSlotSuspended(Slot)) };
			if (bTaken != bSlotPresent[Slot] && Info.RecordSlot)
			{
				Info.RecordSlot(Slot, bTaken);
			}
			bSlotPresent[Slot] = bTaken;
		}
		if (bSlotPresent[Slot])
		{
			if (!SlotControllers[Slot])
			{
				SlotControllers[Slot].Reset(new PlayerInputController(Slot));
			}
			SlotControllers[Slot]->SetLocked(bRecordedSlots || GameContext::Get<PlayerInputController>().IsLocked());
			if (bLive)
			{
				// The player came back: the tank is theirs again.
				if (Tank->IsLeftByPlayer())
				{
					Tank->SetLeftByPlayer(false);
					Tank->SetBotDriven(model::ResourceId());
				}
				bSlotSpawned[Slot] = true;
			}
			else if (!bSlotSpawned[Slot] && !bSeatDied[Slot])
			{
				model::Vec2f Point;
				if (FindSpotBesidePlayer(Point))
				{
					GameContext::Get<ObjectsFactory>().PlaySpawnFlash(Info.World, Point);
					model::JsonValue::Object Overrides;
					Overrides.InsertOrAssign("position", model::JsonValue(Point));
					Overrides.InsertOrAssign("name", model::JsonValue(std::string(model::PlayerNameFor(Slot))));
					const std::string_view Path{ GameContext::Get<ResourceManager>().ResolvePath(ids::configs::PlayerTank, model::ResourceKind::Config).View() };
					if (auto Created = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(Path, Info.World, Overrides))
					{
						Created->SetBounds(Info.Playfield);
						Created->SetColorSlot(static_cast<int>(Slot));
						Created->SetSeat(Slot);
						ApplyLoadout(*Created, Info.GetLoadout ? Info.GetLoadout(Slot) : model::SeatLoadout());
						Vehicle* const Seated = &*Created;
						Created->SetControlListener([this, Slot, Seated](const model::ECommandType InCommand)
							{
								// The AI that took a tank over decides again in a playback, so its commands are not kept.
								if (!Seated->IsBotDriven() && Info.RecordSlotCommand)
								{
									Info.RecordSlotCommand(Slot, InCommand);
								} });
						Created->SetOnKilledCallback([this, Slot, Seated](GameObjectState& InKilled)
							{
								bSeatDied[Slot] = true;
								// A tank left to the AI is nobody's to repair.
								if (!Seated->IsBotDriven() && Info.OnSeatDied)
								{
									Info.OnSeatDied(Slot);
								}
								if (!Info.GetPlayer() && !HasLiveHuman(&InKilled))
								{
									Info.EndLevel(false);
								} });
						bSlotSpawned[Slot] = true;
					}
				}
			}
		}
		else
		{
			// The slot was given up: a living tank goes on under the AI, and a new binding makes a new tank.
			if (SlotControllers[Slot])
			{
				SlotControllers[Slot]->SetLocked(true);
			}
			if (bLive && !Tank->IsBotDriven())
			{
				Tank->SetLeftByPlayer(true);
				// The ally's own bot preset is what a leaving player's tank is driven by.
				std::string PresetName;
				if (config_refs::GetConfig(ids::configs::AllyTank).TryRead("bot_preset", PresetName))
				{
					Tank->SetBotDriven(GameContext::Get<ResourceManager>().FindId(PresetName, model::ResourceKind::Config));
				}
			}
			bSlotSpawned[Slot] = false;
		}
	}
}

bool LevelSimulation::UpdateRules(const float InWorldDelta)
{
	bSlotPresent[0] = bSlotPresent[0] || Info.GetPlayer() != nullptr;
	UpdateSlotTanks();
	// The main player is down and the last other human has left the seat: nobody plays any more.
	if (bSlotPresent[0] && !Info.GetPlayer() && !HasLiveHuman())
	{
		Info.EndLevel(false);
	}
	UpdateAllyCalls();
	bool bWon{ false };
	if (Spawner)
	{
		Spawner->Update(InWorldDelta);
		bWon = Spawner->IsDone();
	}
	if (Script)
	{
		Script->Update(InWorldDelta);
	}
	return bWon;
}
} // namespace game
