#include "model/tilemerge/ForestPlacement.h"

#include <algorithm>
#include <cmath>

namespace game::model
{
namespace
{
	// The base stands a little inside the forest edge; the crown then reaches up over the forest, not over the open ground.
	constexpr float InwardShift{ 0.3f };
	constexpr float Jitter{ 0.25f };
	constexpr int CrownRows{ 2 };

	std::uint32_t Hash(const std::uint32_t InValue)
	{
		std::uint32_t Value{ InValue * 0x9E3779B9u };
		Value ^= Value >> 15;
		Value *= 0x85EBCA6Bu;
		Value ^= Value >> 13;
		return Value;
	}

	float Unit(const std::uint32_t InHash)
	{
		return static_cast<float>(InHash & 0xFFFFu) / 65535.0f;
	}
}

TArray<ForestSprite> ForestPlacement::Place(const int InColumns, const int InRows, const TArray<std::uint8_t>& InForest, const TArray<std::uint8_t>& InBlocked, const unsigned InSeed, const int InVariantCount, const float InDensity)
{
	TArray<ForestSprite> Sprites;
	const std::size_t CellCount{ static_cast<std::size_t>(InColumns) * static_cast<std::size_t>(InRows) };
	if (InColumns <= 0 || InRows <= 0 || InVariantCount <= 0 || InForest.Size() < CellCount)
	{
		return Sprites;
	}
	const auto IndexOf = [&](const int InColumn, const int InRow)
	{
		return static_cast<std::size_t>(InRow) * static_cast<std::size_t>(InColumns) + static_cast<std::size_t>(InColumn);
	};
	const auto IsForest = [&](const int InColumn, const int InRow)
	{
		return InForest[IndexOf(InColumn, InRow)] != 0;
	};
	const auto IsBlocked = [&](const int InColumn, const int InRow)
	{
		return InBlocked.Size() >= CellCount && InColumn >= 0 && InRow >= 0 && InColumn < InColumns && InRow < InRows && InBlocked[IndexOf(InColumn, InRow)] != 0;
	};
	for (int Row = 0; Row < InRows - 1; ++Row)
	{
		for (int Column = 0; Column < InColumns; ++Column)
		{
			// Only the south edge: a forest cell with open ground below it.
			if (!IsForest(Column, Row) || IsForest(Column, Row + 1))
			{
				continue;
			}
			bool bClear{ true };
			for (int NearRow = Row - CrownRows; NearRow <= Row + 1 && bClear; ++NearRow)
			{
				for (int NearColumn = Column - 1; NearColumn <= Column + 1; ++NearColumn)
				{
					if (IsBlocked(NearColumn, NearRow))
					{
						bClear = false;
						break;
					}
				}
			}
			if (!bClear)
			{
				continue;
			}
			const std::uint32_t Base{ Hash(InSeed + static_cast<std::uint32_t>(Row * InColumns + Column) * 7919u) };
			if (Unit(Base) >= InDensity)
			{
				continue;
			}
			ForestSprite Sprite;
			Sprite.Column = static_cast<float>(Column) + 0.5f + (Unit(Hash(Base + 1)) - 0.5f) * 2.0f * Jitter;
			Sprite.Row = static_cast<float>(Row) + 1.0f - InwardShift + (Unit(Hash(Base + 2)) - 0.5f) * Jitter;
			Sprite.Variant = static_cast<int>(Hash(Base + 3) % static_cast<std::uint32_t>(InVariantCount));
			Sprite.bFlip = (Hash(Base + 4) & 1u) != 0;
			Sprites.PushBack(Sprite);
		}
	}
	return Sprites;
}
} // namespace game::model
