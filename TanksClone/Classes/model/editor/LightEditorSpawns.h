#pragma once

#include <string>

#include "model/base/ConfigNode.h"
#include "templates/TContainers.h"

namespace game::model
{
/** One object the lighting editor can put into the middle of its 3x3 map: a level tile for an object or a ground tile for a floor. */
struct LightEditorSpawn
{
	std::string Caption;
	char ObjectTile{ '.' };
	char GroundTile{ '.' };
};

/** The 3x3 map of the lighting editor: the chosen object in the middle, the player and an idle enemy spawner in the corners (a level needs both). */
struct LightEditorMap
{
	TArray<std::string> Rows;
	TArray<std::string> Ground;
};

/** The list of objects the lighting editor can spawn (configs/editor/light_editor.json) and the map built for one of them. */
class LightEditorSpawns
{
public:
	static constexpr char PlayerTile = 'P';
	static constexpr char EnemySpawnTile = 'E';

	void Load(const IConfigNode& InNode)
	{
		Entries.Clear();
		Tileset = InNode.GetValueOr("tileset", Tileset);
		const IConfigNode* const List = InNode.FindChild("spawns");
		for (std::size_t Index = 0; List && Index < List->GetItemCount(); ++Index)
		{
			const IConfigNode& Item{ *List->GetItem(Index) };
			LightEditorSpawn Spawn;
			Spawn.Caption = Item.GetValueOr("caption", std::string());
			const std::string Object{ Item.GetValueOr("object", std::string(".")) };
			const std::string Ground{ Item.GetValueOr("ground", std::string(".")) };
			Spawn.ObjectTile = Object.empty() ? '.' : Object.front();
			Spawn.GroundTile = Ground.empty() ? '.' : Ground.front();
			Entries.PushBack(Spawn);
		}
	}

	int GetCount() const { return static_cast<int>(Entries.Size()); }
	const LightEditorSpawn& Get(const int InIndex) const { return Entries[static_cast<std::size_t>(InIndex)]; }
	const std::string& GetTileset() const { return Tileset; }

	LightEditorMap BuildMap(const int InIndex) const
	{
		LightEditorMap Map;
		const LightEditorSpawn& Spawn{ Get(InIndex) };
		const bool bTank{ Spawn.ObjectTile == PlayerTile };
		Map.Rows.PushBack(std::string("..") + EnemySpawnTile);
		Map.Rows.PushBack(std::string(".") + Spawn.ObjectTile + ".");
		Map.Rows.PushBack(bTank ? std::string("...") : std::string(1, PlayerTile) + "..");
		if (Spawn.GroundTile != '.')
		{
			Map.Ground.PushBack(std::string(3, Spawn.GroundTile));
			Map.Ground.PushBack(std::string(3, Spawn.GroundTile));
			Map.Ground.PushBack(std::string(3, Spawn.GroundTile));
		}
		return Map;
	}

private:
	TArray<LightEditorSpawn> Entries;
	std::string Tileset{ "field" };
};
} // namespace game::model
