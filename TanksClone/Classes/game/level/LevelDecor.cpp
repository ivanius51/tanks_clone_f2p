#include "game/level/LevelDecor.h"

#include <cstdint>

#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "model/tilemerge/TileMergeSettings.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"

namespace game
{
namespace
{
	constexpr unsigned DecorSeedShift{ 307 };

	std::size_t CellIndex(const int InColumn, const int InRow, const int InColumns)
	{
		return static_cast<std::size_t>(InRow) * static_cast<std::size_t>(InColumns) + static_cast<std::size_t>(InColumn);
	}

	TArray<std::uint8_t> BuildGroundMask(const LevelData& InLevel, const model::EMergeMaterial InMaterial)
	{
		const int Columns{ InLevel.GetColumnCount() };
		const int Rows{ InLevel.GetRowCount() };
		const model::LevelLegend& Legend{ GameContext::Get<LevelLegendManager>().Get() };
		TArray<std::uint8_t> Mask;
		Mask.Resize(static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows), 0);
		for (int Row = 0; Row < Rows && Row < static_cast<int>(InLevel.Ground.Size()); ++Row)
		{
			for (int Column = 0; Column < Columns && Column < static_cast<int>(InLevel.Ground[Row].size()); ++Column)
			{
				const model::GroundEntry* const Entry = Legend.FindGround(InLevel.Ground[Row][Column]);
				model::EMergeMaterial Material{ model::EMergeMaterial::Water };
				if (Entry && model::TileMergeSettings::FindMaterial(Entry->Merge, Material) && Material == InMaterial)
				{
					Mask[CellIndex(Column, Row, Columns)] = 1;
				}
			}
		}
		return Mask;
	}
}

unsigned LevelDecor::GetSeed(const LevelData& InLevel)
{
	if (InLevel.Seed)
	{
		return *InLevel.Seed + DecorSeedShift;
	}
	// FNV-1a over the layout: the same level always gets the same decor, headless or not.
	unsigned Hash{ 2166136261u };
	for (const std::string& Row : InLevel.Rows)
	{
		for (const char Tile : Row)
		{
			Hash = (Hash ^ static_cast<unsigned char>(Tile)) * 16777619u;
		}
	}
	return Hash + DecorSeedShift;
}

bool LevelDecor::Place(const LevelData& InLevel, const std::string& InTileset, model::DecorSettings& OutSettings, TArray<model::DecorSprite>& OutPlaced)
{
	const model::IConfigNode* const Config = config_refs::FindChild(ids::configs::Background, "decor");
	if (!Config || !OutSettings.Load(*Config, InTileset))
	{
		return false;
	}
	const int Columns{ InLevel.GetColumnCount() };
	const int Rows{ InLevel.GetRowCount() };
	const model::LevelLegend& Legend{ GameContext::Get<LevelLegendManager>().Get() };
	const std::size_t Cells{ static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows) };
	TArray<std::uint8_t> Blocked;
	Blocked.Resize(Cells, 0);
	TArray<std::uint8_t> Walls;
	Walls.Resize(Cells, 0);
	for (int Row = 0; Row < Rows && Row < static_cast<int>(InLevel.Rows.Size()); ++Row)
	{
		for (int Column = 0; Column < Columns && Column < static_cast<int>(InLevel.Rows[Row].size()); ++Column)
		{
			const char Tile{ InLevel.Rows[Row][Column] };
			const model::LegendEntry* const Entry = Legend.Find(Tile);
			Blocked[CellIndex(Column, Row, Columns)] = Tile != '.' ? 1 : 0;
			Walls[CellIndex(Column, Row, Columns)] = Entry && Entry->Role == model::TileRole::Wall ? 1 : 0;
		}
	}
	// Any floor material (water, mud, road, forest) keeps the decor off: it belongs to the plain ground.
	TArray<std::uint8_t> Floor;
	Floor.Resize(Cells, 0);
	for (const model::EMergeMaterial Material : { model::EMergeMaterial::Water, model::EMergeMaterial::Dirt, model::EMergeMaterial::Road, model::EMergeMaterial::Forest })
	{
		const TArray<std::uint8_t> Mask{ BuildGroundMask(InLevel, Material) };
		for (std::size_t Cell = 0; Cell < Floor.Size() && Cell < Mask.Size(); ++Cell)
		{
			Floor[Cell] = Floor[Cell] || Mask[Cell] ? 1 : 0;
		}
	}
	OutPlaced = model::DecorPlacement::Place(Columns, Rows, Blocked, Walls, Floor, GetSeed(InLevel), OutSettings);
	return true;
}
} // namespace game
