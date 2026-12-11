#include "game/level/LevelRunner.h"

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/control/CommandsManager.h"
#include "game/control/PlayerInputController.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "model/base/Log.h"
#include "viewmodel/GameObjectState.h"
#include "model/tilemerge/GroundMap.h"
#include "services/GroundManager.h"
#include "services/LevelLegendManager.h"
#include "services/ResourceManager.h"

namespace game
{
LevelRunner::LevelRunner()
	: Sim(Spawner, Script, Outcome)
{
}

bool LevelRunner::Start(const LevelData& InLevel, const std::string& InTileset, const ports::FViewLayer InWorld, const bool bInWithBot)
{
	Level = InLevel;
	World = InWorld;
	Playfield = model::RectF{ { 0.0f, 0.0f }, { Level.GetColumnCount() * TileSize, Level.GetRowCount() * TileSize } };
	Session.TotalEnemies = LevelLoader::GetTotalEnemies(Level);

	model::GroundMap Floor;
	Floor.Build(Level.Ground, GameContext::Get<LevelLegendManager>().Get(), Level.GetColumnCount(), Level.GetRowCount());
	GameContext::Get<GroundManager>().Set(std::move(Floor), TileSize);

	Director.Init({ World, &Playfield, &Session, &Level, &Spawner, &Script, Outcome.GetFinishedFlag(), true, false });
	Builder.Reset(new LevelBuilder(Level, InTileset, World, Director));
	Builder->OnBaseLost = [this]()
	{
		Outcome.SetLoseReason("RESULT_BASE_LOST");
		Finish(false);
	};
	while (Builder->Step())
	{
	}

	const model::Vec2f PlayerSpawn = Builder->GetPlayerSpawn();
	Player = Sim.SpawnPlayer(World, Playfield, PlayerSpawn, 1.0f, 1.0f);
	if (!Player)
	{
		return false;
	}
	Player->SetOnKilledCallback([this](GameObjectState&)
		{
			Player = nullptr;
			Finish(false); });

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
	Sim.Start(std::move(Info));

	if (bInWithBot)
	{
		Bot.Reset(new PlayerBot());
	}
	return true;
}

void LevelRunner::Step(const float InDelta)
{
	if (Outcome.IsFinished() || InDelta <= 0.0f)
	{
		return;
	}
	Elapsed += InDelta;
	// What the engine's clock driver does before the scene's frame: loads, then the clock, scheduler and timers, then the queued commands.
	GameContext::Get<ResourceManager>().Pump();
	GameContext::Get().Tick(InDelta * 1000.0f);
	GameContext::Get<CommandsManager>().ForceSend();
	Sim.BeginFrame();
	const float WorldDelta = InDelta * Sim.GetWorldScale();
	Sim.UpdateObjects(InDelta);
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
	if (Sim.UpdateRules(WorldDelta))
	{
		Finish(true);
	}
	Director.Update(WorldDelta);
	// The end of the frame: what the log kept back goes out.
	model::Log::Flush();
}

float LevelRunner::RunUntilFinished(const float InFrame, const float InLimit)
{
	const float Begin = Elapsed;
	while (!Outcome.IsFinished() && Elapsed - Begin < InLimit)
	{
		Step(InFrame);
	}
	return Elapsed - Begin;
}

void LevelRunner::Finish(const bool bInWon)
{
	Outcome.Finish(bInWon);
}
} // namespace game

namespace game
{
std::string LevelRunner::DescribeMap() const
{
	const int Rows = Level.GetRowCount();
	const int Columns = Level.GetColumnCount();
	TArray<std::string> Grid;
	for (const std::string& Row : Level.Rows)
	{
		Grid.PushBack(Row);
	}
	const auto Put = [&Grid, Rows, Columns](const model::Vec2f& InPosition, const char InMark)
	{
		const int Column = static_cast<int>(InPosition.X / TileSize);
		const int Row = Rows - 1 - static_cast<int>(InPosition.Y / TileSize);
		if (Column >= 0 && Column < Columns && Row >= 0 && Row < Rows)
		{
			Grid[static_cast<size_t>(Row)][static_cast<size_t>(Column)] = InMark;
		}
	};
	// The tiles say what was built; what still stands is drawn over them, so a broken wall shows as the empty cell it left.
	for (std::string& Row : Grid)
	{
		for (char& Cell : Row)
		{
			Cell = '.';
		}
	}
	const ObjectsFactory& Factory = GameContext::Get<ObjectsFactory>();
	Factory.ForEachObject(EObjectType::Wall, [&Put](const FGameObjectHandle& InObject)
		{ Put(InObject->GetPosition(), '#'); });
	Factory.ForEachObject(EObjectType::Pickup, [&Put](const FGameObjectHandle& InObject)
		{ Put(InObject->GetPosition(), '+'); });
	Factory.ForEachObject(EObjectType::Bullet, [&Put](const FGameObjectHandle& InObject)
		{ Put(InObject->GetPosition(), 'o'); });
	// Where enemies come in, so an empty map still shows where they will appear.
	if (Builder)
	{
		for (const auto& Spawn : Builder->GetEnemySpawns())
		{
			for (const model::Vec2f& Point : Spawn.Value)
			{
				Put(Point, 's');
			}
		}
	}
	// Enemies are numbered (the legend below names them); the player is P.
	std::string Legend;
	int EnemyNumber = 0;
	Factory.ForEachObject(EObjectType::Vehicle, [&](const FGameObjectHandle& InObject)
		{
			if (InObject->GetTeam() == ETeam::Player)
			{
				Put(InObject->GetPosition(), 'P');
				return;
			}
			++EnemyNumber;
			Put(InObject->GetPosition(), EnemyNumber <= 9 ? static_cast<char>('0' + EnemyNumber) : 'E');
			Legend += std::to_string(EnemyNumber) + " " + std::string(InObject->GetName().View()) + " hp " + std::to_string(InObject->GetHealth()) + " at " + std::to_string(static_cast<int>(InObject->GetPosition().X / TileSize)) + "," + std::to_string(Rows - 1 - static_cast<int>(InObject->GetPosition().Y / TileSize)) + "\n";
		});

	std::string Text = "map " + std::to_string(Columns) + "x" + std::to_string(Rows) + " at " + std::to_string(static_cast<int>(Elapsed)) + " s, kills "
					   + std::to_string(Session.Kills) + "/" + std::to_string(Session.TotalEnemies) + ", player " + (Player ? "hp " + std::to_string(Player->GetHealth()) : std::string("gone")) + "\n";
	for (const std::string& Row : Grid)
	{
		Text += Row + "\n";
	}
	return Text + Legend + "s = enemy spawn, # wall, o bullet, + pickup, digits enemies, P player" + "\n";
}
} // namespace game
