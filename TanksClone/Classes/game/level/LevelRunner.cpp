#include "game/level/LevelRunner.h"
#include "model/progression/DifficultyBook.h"
#include "services/DifficultyManager.h"
#include "services/ProfileManager.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/headless/NullView.h"
#include "game/control/CommandsManager.h"
#include "game/control/PlayerInputController.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "model/base/Log.h"
#include "model/base/Random.h"
#include "model/base/Scheduler.h"
#include "model/base/SimulationClock.h"
#include "model/replay/Replay.h"
#include "viewmodel/GameObjectState.h"
#include "model/tilemerge/GroundMap.h"
#include "services/GroundManager.h"
#include "services/LevelLegendManager.h"
#include "services/ResourceManager.h"

namespace game
{
LevelRunner::LevelRunner()
	: Sim(Spawner, Script)
{
}

void LevelRunner::StartRecording(const std::uint64_t InSeed, const std::filesystem::path& InFolder)
{
	// The session is made in Start, when the level is known: its preconditions carry the level, so the game can play the file alone.
	bRecordWanted = true;
	RecordSeed = InSeed;
	RecordFolder = InFolder;
}

void LevelRunner::StopRecording()
{
	if (Replay)
	{
		Replay->Finish();
	}
}

namespace
{
	/** Guests like the owner: their profile's upgrades, never damage. */
	model::SeatLoadout MakeGuestLoadout(const std::size_t InSlot)
	{
		ProfileManager& Profiles{ GameContext::Get<ProfileManager>() };
		Profiles.EnsureSeatProfile(InSlot);
		model::SeatLoadout Result{ Profiles.MakeLoadout(InSlot) };
		Result.DamageSteps = 0;
		return Result;
	}
}

bool LevelRunner::Start(const LevelData& InLevel, const std::string& InTileset, const ports::FViewLayer InWorld, const bool bInWithBot)
{
	Level = InLevel;
	World = InWorld;
	if (bRecordWanted)
	{
		ProfileManager& Profiles{ GameContext::Get<ProfileManager>() };
		model::ReplayPreconditions Before;
		Before.Level = std::to_string(LevelIndex);
		Before.LevelData = LevelLoader::ToJson(Level);
		Before.LevelIndex = LevelIndex;
		Before.Difficulty = Profiles.GetOwner().Difficulty;
		for (const auto& Upgrade : Profiles.GetOwner().Upgrades)
		{
			Before.Upgrades.PushBack({ std::string(Upgrade.Key.View()), Upgrade.Value });
		}
		Before.Build = __DATE__ " " __TIME__;
		ReplayRequest Request;
		Request.bRecord = true;
		if (RecordSeed != 0)
		{
			Request.Seed.Set(RecordSeed);
		}
		Replay = ReplaySession::Create(std::move(Request), std::move(Before), RecordFolder);
		if (Replay)
		{
			// The same seed and preconditions: cooldowns, spawns and enemy choices repeat.
			model::GameRandom().SetSeed(Replay->GetSeed());
		}
	}
	// Every run counts its game time from zero, so timers fall due on the same frames as in a recorded level.
	GameContext::Get<model::SimulationClock>().ResetGameplay();
	Playfield = model::RectF{ { 0.0f, 0.0f }, { Level.GetColumnCount() * TileSize, Level.GetRowCount() * TileSize } };
	if (bScaleDifficulty)
	{
		for (Wave& CurrentWave : Level.Waves)
		{
			for (WaveEntry& Entry : CurrentWave.Entries)
			{
				Entry.Count = model::DifficultyBook::ScaleCount(Entry.Count, GameContext::Get<DifficultyManager>().GetCurrent().SpawnCount);
			}
		}
	}
	Session.TotalEnemies = LevelLoader::GetTotalEnemies(Level);

	model::GroundMap Floor;
	Floor.Build(Level.Ground, GameContext::Get<LevelLegendManager>().Get(), Level.GetColumnCount(), Level.GetRowCount());
	GameContext::Get<GroundManager>().Set(std::move(Floor), TileSize);

	Director.Init({ World, &Playfield, &Session, &Level, &Spawner, &Script, Outcome.GetFinishedFlag(), !bScaleDifficulty, false });
	Builder.Reset(new LevelBuilder(Level, InTileset, World, Director));
	Builder->OnBaseLost = [this]()
	{
		Outcome.SetLoseReason("RESULT_BASE_LOST");
		Finish(false);
	};
	while (Builder->Step())
	{
	}

	const model::Vec2f PlayerSpawn{ Builder->GetPlayerSpawn() };
	// A run without a scene: the owner's upgrades, never damage.
	model::SeatLoadout Loadout{ GameContext::Get<ProfileManager>().MakeLoadout(0) };
	Loadout.DamageSteps = 0;
	Player = Sim.SpawnPlayer(World, Playfield, PlayerSpawn, Loadout);
	if (!Player)
	{
		return false;
	}
	if (Replay)
	{
		Player->SetControlListener([this](const ECommandType InCommand)
			{ Replay->Record(InCommand); });
	}
	Player->SetOnKilledCallback([this](GameObjectState& InKilled)
		{
			Player = nullptr;
			if (!LevelSimulation::HasLiveHuman(&InKilled))
			{
				Finish(false);
			} });

	if (Level.bAlly)
	{
		Sim.SpawnAlly(World, Playfield, PlayerSpawn + model::Vec2f(TileSize, 0.0f));
	}

	LevelSimulation::StartInfo Info;
	Info.World = World;
	Info.Playfield = Playfield;
	Info.Level = &Level;
	Info.EnemySpawns = &Builder->GetEnemySpawns();
	Info.Session = &Session;
	Info.Director = &Director;
	Info.ShowBanner = [](const std::string&) {};
	Info.GetPlayer = [this]() -> const Vehicle*
	{ return Player; };
	Info.EndLevel = [this](const bool bInWon)
	{ Finish(bInWon); };
	Info.GetLoadout = &MakeGuestLoadout;
	Info.RecordSlot = [this](const std::size_t InSlot, const bool bInTaken)
	{
		if (Replay)
		{
			if (bInTaken)
			{
				Replay->RecordLoadout(InSlot, MakeGuestLoadout(InSlot));
			}
			Replay->RecordSlot(InSlot, bInTaken);
		}
	};
	Info.RecordSlotCommand = [this](const std::size_t InSlot, const ECommandType InCommand)
	{
		if (Replay)
		{
			Replay->RecordSlotCommand(InSlot, InCommand);
		}
	};
	Sim.Start(std::move(Info));

	if (bInWithBot)
	{
		Bot.Reset(new PlayerBot());
	}
	return true;
}

void LevelRunner::Step(const float InRawDelta)
{
	if (Outcome.IsFinished() || InRawDelta <= 0.0f)
	{
		return;
	}
	// Whole microseconds, as a recorded level gets its frames: a timer that falls due at exactly one second fires on the same frame.
	const float InDelta{ static_cast<float>(std::max(1.0f, std::round(InRawDelta * 1000000.0f))) * 0.000001f };
	Elapsed += InDelta;
	// What the engine's clock driver does before the scene's frame: loads, then the clock, scheduler and timers, then the queued commands.
	headless::NullObjectVisual::RunPendingDetaches();
	GameContext::Get<ResourceManager>().Pump();
	if (Replay)
	{
		Replay->RecordFrame(static_cast<std::uint32_t>(std::lround(InDelta * 1000000.0f)));
	}
	model::Scheduler& Events{ GameContext::Get<model::Scheduler>() };
	if (FrameIndex < DueEventCounts.size())
	{
		TOptional<std::uint32_t> Limit;
		Limit.Set(DueEventCounts[FrameIndex]);
		Events.SetRunLimit(Limit);
	}
	++FrameIndex;
	GameContext::Get().Tick(InDelta * 1000.0f);
	Events.SetRunLimit(TOptional<std::uint32_t>());
	if (Replay)
	{
		Replay->RecordDueEvents(GameContext::Get<model::Scheduler>().GetLastRunCount());
	}
	GameContext::Get<CommandsManager>().ForceSend();
	Sim.BeginFrame();
	const float WorldDelta{ InDelta * Sim.GetWorldScale() };
	// The bot decides before the tanks move, as in a recorded level: that is when a playback sends the same commands.
	if (Bot)
	{
		if (GameContext::Get<PlayerInputController>().IsLocked())
		{
			Bot->Halt();
		}
		else
		{
			Bot->Update(InDelta);
		}
	}
	Sim.UpdateObjects(InDelta);
	if (Sim.UpdateRules(WorldDelta))
	{
		Finish(true);
	}
	Director.Update(WorldDelta);
	if (Replay && Replay->IsCheckStep() && !Outcome.IsFinished())
	{
		Replay->Check(ComputeStateHash(Replay->HashesSeatTotals() ? &Session : nullptr));
	}
	// The end of the frame: what the log kept back goes out.
	model::Log::Flush();
}

float LevelRunner::RunUntilFinished(const float InFrame, const float InLimit)
{
	const float Begin{ Elapsed };
	while (!Outcome.IsFinished() && Elapsed - Begin < InLimit)
	{
		Step(InFrame);
	}
	return Elapsed - Begin;
}

void LevelRunner::Finish(const bool bInWon)
{
	if (Outcome.Finish(bInWon) && Replay)
	{
		Replay->Finish();
	}
}
} // namespace game

namespace game
{
std::string LevelRunner::DescribeMap(const char InDelimiter, const int InCellWidth) const
{
	const int Rows{ Level.GetRowCount() };
	const int Columns{ Level.GetColumnCount() };
	// Each cell lists everything in it, so a tank on a pickup or a bullet in a doorway both show: "1o" is enemy 1 and a bullet.
	TArray<std::string> Cells;
	Cells.Resize(static_cast<size_t>(Rows * Columns));
	const auto Put = [&Cells, Rows, Columns](const model::Vec2f& InPosition, const std::string& InMark)
	{
		const int Column = static_cast<int>(InPosition.X / TileSize);
		const int Row{ Rows - 1 - static_cast<int>(InPosition.Y / TileSize) };
		if (Column >= 0 && Column < Columns && Row >= 0 && Row < Rows)
		{
			Cells[static_cast<size_t>(Row * Columns + Column)] += InMark;
		}
	};
	const ObjectsFactory& Factory{ GameContext::Get<ObjectsFactory>() };
	if (Builder)
	{
		for (const auto& Spawn : Builder->GetEnemySpawns())
		{
			for (const model::Vec2f& Point : Spawn.Value)
			{
				Put(Point, "s");
			}
		}
	}
	Factory.ForEachObject(EObjectType::Wall, [&Put](const FGameObjectHandle& InObject)
		{ Put(InObject->GetPosition(), "#"); });
	Factory.ForEachObject(EObjectType::Pickup, [&Put](const FGameObjectHandle& InObject)
		{ Put(InObject->GetPosition(), "+"); });
	Factory.ForEachObject(EObjectType::Bullet, [&Put](const FGameObjectHandle& InObject)
		{ Put(InObject->GetPosition(), "o"); });
	std::string Legend;
	int EnemyNumber{ 0 };
	Factory.ForEachObject(EObjectType::Vehicle, [&](const FGameObjectHandle& InObject)
		{
			if (InObject->GetTeam() == ETeam::Player)
			{
				Put(InObject->GetPosition(), "P");
				return;
			}
			++EnemyNumber;
			Put(InObject->GetPosition(), std::to_string(EnemyNumber));
			Legend += std::to_string(EnemyNumber) + " " + std::string(InObject->GetName().View()) + " hp " + std::to_string(InObject->GetHealth()) + " at " + std::to_string(static_cast<int>(InObject->GetPosition().X / TileSize)) + "," + std::to_string(Rows - 1 - static_cast<int>(InObject->GetPosition().Y / TileSize)) + "\n"; });

	std::string Text{ "map " + std::to_string(Columns) + "x" + std::to_string(Rows) + " at " + std::to_string(static_cast<int>(Elapsed)) + " s, kills "
					  + std::to_string(Session.Kills) + "/" + std::to_string(Session.TotalEnemies) + ", player " + (Player ? "hp " + std::to_string(Player->GetHealth()) : std::string("gone")) + "\n" };
	for (int Row = 0; Row < Rows; ++Row)
	{
		for (int Column = 0; Column < Columns; ++Column)
		{
			const std::string& Cell{ Cells[static_cast<size_t>(Row * Columns + Column)] };
			std::string Shown{ Cell.empty() ? std::string(".") : Cell };
			if (static_cast<int>(Shown.size()) < InCellWidth)
			{
				Shown.append(static_cast<size_t>(InCellWidth) - Shown.size(), ' ');
			}
			Text += (Column > 0 ? std::string(1, InDelimiter) : std::string()) + Shown;
		}
		Text += "\n";
	}
	return Text + Legend + "cells: . empty, s enemy spawn, # wall, o bullet, + pickup, digits enemies (see the list), P player; several in one cell are joined, e.g. 2o" + "\n";
}
} // namespace game

namespace game
{
std::uint64_t LevelRunner::ComputeStateHash(const model::GameSession* const InSession)
{
	model::StateHash Hash;
	for (const EObjectType Type : { EObjectType::Vehicle, EObjectType::Bullet, EObjectType::Wall, EObjectType::Pickup })
	{
		GameContext::Get<ObjectsFactory>().ForEachObject(Type, [&Hash](const FGameObjectHandle& InObject)
			{
				// Being removed: a view that has no engine to take the node off leaves a frame earlier or later, which is no part of the game.
				if (InObject->IsDestroying())
				{
					return;
				}
				Hash.AddFloat(InObject->GetPosition().X);
				Hash.AddFloat(InObject->GetPosition().Y);
				Hash.Add(static_cast<std::uint64_t>(InObject->GetHealth())); });
	}
	Hash.Add(model::GameRandom().GetState());
	if (InSession)
	{
		for (const model::SeatTotals& Seat : InSession->Seats)
		{
			Hash.Add(static_cast<std::uint64_t>(Seat.Score));
			Hash.Add(static_cast<std::uint64_t>(Seat.Kills));
		}
	}
	return Hash.Get();
}
} // namespace game
