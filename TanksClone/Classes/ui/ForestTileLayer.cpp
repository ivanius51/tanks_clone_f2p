#include "ui/ForestTileLayer.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/GameConstants.h"
#include "model/tilemerge/TileMergeSettings.h"

namespace game::view::cocos
{
namespace
{
	// Borders of the textures that only repeat the other side (reference_assets/tools/autumn_textures.py), as parts of the used area.
	constexpr float AtlasPadding{ 4.0f / 2048.0f };
	constexpr float CanopyPadding{ 1.0f / 512.0f };

	constexpr float PixelsPerTile{ 32.0f };
	// The ragged rim is made of square blocks this wide (in pixels of a 32 px tile).
	constexpr float RimBlockPx{ 2.0f };
	constexpr int BlocksPerTile{ static_cast<int>(PixelsPerTile / RimBlockPx) };

	/** 0..1, the same for the same block of the map in every run. */
	float BlockNoise(const int InX, const int InY)
	{
		std::uint32_t Hash{ static_cast<std::uint32_t>(InX) * 374761393u + static_cast<std::uint32_t>(InY) * 668265263u };
		Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
		return static_cast<float>((Hash ^ (Hash >> 16)) & 0xFFFFu) / 65536.0f;
	}

	/** One repeat of the forest in the texture, cut into Period x Period cells. */
	struct CellSheet
	{
		cocos2d::Texture2D* Texture{ nullptr };
		cocos2d::Vec2 Origin;
		cocos2d::Size Cell;
		int Period{ 1 };

		/** Adds the part `InPart` (in tiles, from the top left) of the map cell InColumn, InRow, which may lie outside the forest. */
		void Add(cocos2d::Node& InLayer, const int InColumn, const int InRow, const int InRows, const cocos2d::Rect& InPart) const
		{
			const cocos2d::Rect Cut(Origin.x + (static_cast<float>(InColumn % Period) + InPart.origin.x) * Cell.width, Origin.y + (static_cast<float>(InRow % Period) + InPart.origin.y) * Cell.height,
				InPart.size.width * Cell.width, InPart.size.height * Cell.height);
			cocos2d::Sprite* const Sprite = cocos2d::Sprite::createWithTexture(Texture, Cut);
			Sprite->setAnchorPoint(cocos2d::Vec2::ZERO);
			Sprite->setScale(TileSize / Cell.width, TileSize / Cell.height);
			Sprite->setPosition((static_cast<float>(InColumn) + InPart.origin.x) * TileSize, (static_cast<float>(InRows - InRow) - InPart.origin.y - InPart.size.height) * TileSize);
			InLayer.addChild(Sprite);
		}
	};

	/** How many blocks the block InX, InY of a cell lies from the neighbour cell on the side InSideX, InSideY (-1, 0, 1). */
	int BlocksFrom(const int InSideX, const int InSideY, const int InX, const int InY)
	{
		const int Across{ InSideX < 0 ? InX : (InSideX > 0 ? BlocksPerTile - 1 - InX : 0) };
		const int Down{ InSideY < 0 ? InY : (InSideY > 0 ? BlocksPerTile - 1 - InY : 0) };
		return std::max(Across, Down);
	}

	/** `InArea` is the repeating part of the texture in 0..1; one repeat spans InTiles cells. */
	cocos2d::Node* CreateCells(const std::string& InPath, const cocos2d::Rect& InArea, const float InTiles, const float InRimPx, const int InColumns, const int InRows, const TArray<std::uint8_t>& InForest)
	{
		CellSheet Sheet;
		Sheet.Texture = InPath.empty() ? nullptr : cocos2d::Director::getInstance()->getTextureCache()->addImage(InPath);
		if (!Sheet.Texture)
		{
			return nullptr;
		}
		const cocos2d::Size Size{ Sheet.Texture->getContentSize() };
		Sheet.Period = std::max(1, static_cast<int>(std::lround(InTiles)));
		Sheet.Origin = cocos2d::Vec2(InArea.origin.x * Size.width, InArea.origin.y * Size.height);
		Sheet.Cell = cocos2d::Size(InArea.size.width * Size.width / static_cast<float>(Sheet.Period), InArea.size.height * Size.height / static_cast<float>(Sheet.Period));
		const auto IsForest = [&](const int InColumn, const int InRow)
		{
			return InColumn >= 0 && InColumn < InColumns && InRow >= 0 && InRow < InRows
				   && InForest[static_cast<std::size_t>(InRow) * static_cast<std::size_t>(InColumns) + static_cast<std::size_t>(InColumn)] != 0;
		};
		const int Depth{ std::min(BlocksPerTile, static_cast<int>(std::lround(InRimPx / RimBlockPx))) };
		cocos2d::Node* const Layer = cocos2d::Node::create();
		for (int Row = 0; Row < InRows; ++Row)
		{
			for (int Column = 0; Column < InColumns; ++Column)
			{
				if (IsForest(Column, Row))
				{
					Sheet.Add(*Layer, Column, Row, InRows, cocos2d::Rect(0.0f, 0.0f, 1.0f, 1.0f));
					continue;
				}
				// a cell outside the forest gets blocks near the forest around it, fewer the farther they are
				for (int Block = 0; Depth > 0 && Block < BlocksPerTile * BlocksPerTile; ++Block)
				{
					const int X{ Block % BlocksPerTile };
					const int Y{ Block / BlocksPerTile };
					int Nearest{ Depth };
					for (int Side = 0; Side < 9; ++Side)
					{
						const int SideX{ Side % 3 - 1 };
						const int SideY{ Side / 3 - 1 };
						if (IsForest(Column + SideX, Row + SideY))
						{
							Nearest = std::min(Nearest, BlocksFrom(SideX, SideY, X, Y));
						}
					}
					if (Nearest < Depth && BlockNoise(Column * BlocksPerTile + X, Row * BlocksPerTile + Y) < 1.0f - (static_cast<float>(Nearest) + 0.5f) / static_cast<float>(Depth))
					{
						constexpr float Part{ 1.0f / static_cast<float>(BlocksPerTile) };
						Sheet.Add(*Layer, Column, Row, InRows, cocos2d::Rect(static_cast<float>(X) * Part, static_cast<float>(Y) * Part, Part, Part));
					}
				}
			}
		}
		return Layer;
	}
}

cocos2d::Node* ForestTileLayer::CreateGround(const model::TileMergeSettings& InSettings, const int InColumns, const int InRows, const TArray<std::uint8_t>& InForest)
{
	// the forest slot is the top right quarter of the materials atlas
	const cocos2d::Rect Slot(0.5f + AtlasPadding, AtlasPadding, 0.5f - 2.0f * AtlasPadding, 0.5f - 2.0f * AtlasPadding);
	return CreateCells(InSettings.GetTexturePath(), Slot, InSettings.GetForestTextureTiles(), InSettings.GetForestEdgePx(), InColumns, InRows, InForest);
}

cocos2d::Node* ForestTileLayer::CreatePictured(const model::TileMergeSettings& InSettings, const model::EMergeMaterial InMaterial, const int InColumns, const int InRows, const TArray<std::uint8_t>& InCells)
{
	// atlas quarters: water top left, dirt bottom left, road bottom right
	const float Left{ InMaterial == model::EMergeMaterial::Road ? 0.5f : 0.0f };
	const float Top{ InMaterial == model::EMergeMaterial::Water ? 0.0f : 0.5f };
	const cocos2d::Rect Slot(Left + AtlasPadding, Top + AtlasPadding, 0.5f - 2.0f * AtlasPadding, 0.5f - 2.0f * AtlasPadding);
	return CreateCells(InSettings.GetTexturePath(), Slot, InSettings.GetGroundTextureTiles(), InSettings.GetForestEdgePx(), InColumns, InRows, InCells);
}

cocos2d::Node* ForestTileLayer::CreateCanopy(const model::TileMergeSettings& InSettings, const int InColumns, const int InRows, const TArray<std::uint8_t>& InForest)
{
	const cocos2d::Rect Whole(CanopyPadding, CanopyPadding, 1.0f - 2.0f * CanopyPadding, 1.0f - 2.0f * CanopyPadding);
	return CreateCells(InSettings.GetCanopyTexturePath(), Whole, InSettings.GetCanopyTextureTiles(), InSettings.GetForestEdgePx(), InColumns, InRows, InForest);
}
} // namespace game::view::cocos
