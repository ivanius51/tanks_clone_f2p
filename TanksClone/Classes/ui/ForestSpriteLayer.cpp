#include "ui/ForestSpriteLayer.h"

#include <string>

#include "core/GameConstants.h"
#include "model/tilemerge/TileMergeSettings.h"

namespace game::view::cocos
{
namespace
{
	// The picture ends in a soft shadow: the base point of the clump is this far up from the bottom edge.
	constexpr float BaseAnchorY{ 0.16f };
}

ForestSpriteLayer* ForestSpriteLayer::Create(const model::TileMergeSettings& InSettings, const int InColumns, const int InRows, const TArray<std::uint8_t>& InForest, const TArray<std::uint8_t>& InBlocked, const unsigned InSeed)
{
	if (InSettings.GetTreeSpritePath().empty() || InSettings.GetTreeSpriteDensity() <= 0.0f)
	{
		return nullptr;
	}
	ForestSpriteLayer* const Layer = new ForestSpriteLayer();
	Layer->Build(InSettings, InColumns, InRows, InForest, InBlocked, InSeed);
	if (Layer->getChildrenCount() == 0)
	{
		delete Layer;
		return nullptr;
	}
	Layer->autorelease();
	return Layer;
}

void ForestSpriteLayer::Build(const model::TileMergeSettings& InSettings, const int InColumns, const int InRows, const TArray<std::uint8_t>& InForest, const TArray<std::uint8_t>& InBlocked, const unsigned InSeed)
{
	init();
	const TArray<model::ForestSprite> Placed{ model::ForestPlacement::Place(InColumns, InRows, InForest, InBlocked, InSeed, InSettings.GetTreeSpriteCount(), InSettings.GetTreeSpriteDensity()) };
	for (const model::ForestSprite& Placement : Placed)
	{
		const std::string Path{ InSettings.GetTreeSpritePath() + "_" + std::to_string(Placement.Variant) + ".png" };
		cocos2d::Sprite* const Sprite = cocos2d::Sprite::create(Path);
		if (!Sprite)
		{
			continue;
		}
		const float Scale{ InSettings.GetTreeSpriteTiles() * TileSize / Sprite->getContentSize().width };
		Sprite->setAnchorPoint(cocos2d::Vec2(0.5f, BaseAnchorY));
		Sprite->setScale(Placement.bFlip ? -Scale : Scale, Scale);
		const float Y{ (static_cast<float>(InRows) - Placement.Row) * TileSize };
		Sprite->setPosition(Placement.Column * TileSize, Y);
		addChild(Sprite, -static_cast<int>(Y));
	}
}
} // namespace game::view::cocos
