#include "game/level/LevelBuilder.h"

#include <algorithm>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/ObjectsFactory.h"
#include "game/level/LevelDecor.h"
#include "game/objects/Wall.h"
#include "model/base/ConfigNode.h"
#include "services/LevelLegendManager.h"
#include "services/ResourceManager.h"
#include "game/ResourceManifest.h"
#include "game/level/LevelLoader.h"
#include "game/level/BattleDirector.h"
#include "model/base/ResourceId.h"
#include "ports/IMergedWalls.h"
#include "model/base/MathTypes.h"

namespace game
{
namespace
{
	std::string_view ConfigPath(const model::ResourceId& InConfig)
	{
		return GameContext::Get<ResourceManager>().ResolvePath(InConfig, model::ResourceKind::Config).View();
	}

	model::JsonValue::Object PositionOverride(const model::Vec2f& InPosition)
	{
		model::JsonValue::Object Overrides;
		Overrides.InsertOrAssign("position", model::JsonValue(InPosition));
		return Overrides;
	}
}

GameObjectState* LevelBuilder::SpawnWall(const model::ResourceId& InConfig, const model::Vec2f& InPosition)
{
	const std::string_view Path{ ConfigPath(InConfig) };
	const model::IConfigNode& ConfigData{ GameContext::Get<ConfigReader>().GetConfig(Path) };
	model::JsonValue::Object Overrides{ PositionOverride(InPosition) };
	if (ConfigData.GetValueOr("tileset_frame", true))
	{
		Overrides.InsertOrAssign("texture_path", model::JsonValue(ResourceManifest::GetTilesetFrame(Tileset, ConfigData.GetValueOr("texture_path", ""))));
	}
	GameObjectState* const Created = GameContext::Get<ObjectsFactory>().CreateFromConfig(Path, World, Overrides).Get();
	if (Wall* const CreatedWall = ObjectCast<Wall>(Created); CreatedWall && OnWallBuilt)
	{
		OnWallBuilt(*CreatedWall);
	}
	return Created;
}

void LevelBuilder::PlaceDecorBlockers()
{
	model::DecorSettings Settings;
	TArray<model::DecorSprite> Placed;
	if (!LevelDecor::Place(Level, Tileset, Settings, Placed))
	{
		return;
	}
	const std::string_view Path{ ConfigPath(ids::configs::DecorBlock) };
	const int Rows{ Level.GetRowCount() };
	for (const model::DecorSprite& Sprite : Placed)
	{
		const TArray<model::DecorItemDef>& Items{ Settings.GetItems() };
		if (Sprite.Item < 0 || static_cast<std::size_t>(Sprite.Item) >= Items.Size() || Items[static_cast<std::size_t>(Sprite.Item)].Group != model::DecorGroup::Big)
		{
			continue;
		}
		for (const model::DecorFootprint& Square : model::DecorPlacement::GetFootprint(Sprite, Items[static_cast<std::size_t>(Sprite.Item)]))
		{
			model::JsonValue::Object Overrides{ PositionOverride(model::Vec2f(Square.Column, static_cast<float>(Rows) - Square.Row) * TileSize) };
			Overrides.InsertOrAssign("collision_width_tiles", model::JsonValue(Square.Size));
			Overrides.InsertOrAssign("collision_height_tiles", model::JsonValue(Square.Size));
			GameContext::Get<ObjectsFactory>().CreateFromConfig(Path, World, Overrides);
		}
	}
}

bool LevelBuilder::Step()
{
	const model::LevelLegend& Legend{ GameContext::Get<LevelLegendManager>().Get() };
	const int Rows{ Level.GetRowCount() };
	const int Columns{ Level.GetColumnCount() };
	const TArray<model::LevelObject>& Objects{ Level.Layers.GetObjects() };
	if (BuildIndex >= Rows * Columns)
	{
		const std::size_t ObjectIndex{ static_cast<std::size_t>(BuildIndex - Rows * Columns) };
		if (ObjectIndex >= Objects.Size())
		{
			if (!bDecorBlocked)
			{
				bDecorBlocked = true;
				PlaceDecorBlockers();
			}
			return false;
		}
		const model::LevelObject& Object{ Objects[ObjectIndex] };
		const model::Vec2f Position{ (Object.Column + 0.5f) * TileSize, (Rows - Object.Row - 0.5f) * TileSize };
		GameContext::Get<ObjectsFactory>().CreateFromConfig(ConfigPath(model::ResourceId(Object.Config)), World, PositionOverride(Position));
		++BuildIndex;
		return true;
	}
	const int Row{ BuildIndex / Columns };
	const int Column{ BuildIndex % Columns };
	++BuildIndex;
	const model::Vec2f Position{ (Column + 0.5f) * TileSize, (Rows - Row - 0.5f) * TileSize };
	const char Tile{ Level.Rows[Row][Column] };
	const model::LegendEntry* const Entry = Legend.Find(Tile);
	if (!Entry)
	{
		return true;
	}
	const model::ResourceId Config(Entry->Config);
	switch (Entry->Role)
	{
	case model::TileRole::Wall:
	{
		GameObjectState* const Built = SpawnWall(Config, Position);
		if (Built && Entry->bIsBase)
		{
			Built->SetOnKilledCallback([this](GameObjectState&)
				{
						if (OnBaseLost)
						{
							OnBaseLost();
						} });
		}
		break;
	}
	case model::TileRole::Pickup:
		Director.SpawnCrate(Position, ConfigPath(Config));
		break;
	case model::TileRole::Crate:
		Director.SpawnCrate(Position, "");
		break;
	case model::TileRole::Building:
	{
		// The tile marks the top left cell; the building stands on the cells it covers.
		const float Shift{ (static_cast<float>(Entry->SizeTiles) - 1.0f) * 0.5f * TileSize };
		Director.SpawnBuilding(ConfigPath(Config), model::Vec2f{ Position.X + Shift, Position.Y - Shift });
		break;
	}
	case model::TileRole::Prop:
		GameContext::Get<ObjectsFactory>().CreateFromConfig(ConfigPath(Config), World, PositionOverride(Position));
		break;
	case model::TileRole::Player:
		PlayerSpawn = Position;
		break;
	case model::TileRole::Spawner:
		EnemySpawns[Tile].PushBack(Position);
		break;
	case model::TileRole::Empty:
		break;
	}
	return true;
}

float LevelBuilder::GetProgress() const
{
	const int Total{ std::max(1, Level.GetRowCount() * Level.GetColumnCount() + static_cast<int>(Level.Layers.GetObjects().Size())) };
	return static_cast<float>(BuildIndex) / static_cast<float>(Total);
}
} // namespace game
