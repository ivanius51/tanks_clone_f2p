#include "ui/DecorLayer.h"

#include <algorithm>

#include "core/GameConstants.h"

namespace game::view::cocos
{
namespace
{
	constexpr float StandingAnchorY = 0.1f;
	constexpr GLubyte ShadowOpacity = 80;
	constexpr float ShadowOffsetShare = 0.06f; // of the sprite height, down and to the right
}

DecorLayer* DecorLayer::Create(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, const int InRows, const bool bInOverWalls)
{
	DecorLayer* const Layer = new DecorLayer();
	Layer->Build(InSettings, InSprites, InRows, bInOverWalls);
	if (Layer->getChildrenCount() == 0)
	{
		delete Layer;
		return nullptr;
	}
	Layer->autorelease();
	return Layer;
}

void DecorLayer::Build(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, const int InRows, const bool bInOverWalls)
{
	init();
	const TArray<model::DecorItemDef>& Items = InSettings.GetItems();
	const std::uint8_t* const Tint = InSettings.GetTint();
	for (const model::DecorSprite& Placed : InSprites)
	{
		const model::DecorItemDef& Item = Items[static_cast<std::size_t>(Placed.Item)];
		if ((Item.Group == model::DecorGroup::Feet) != bInOverWalls)
		{
			continue;
		}
		cocos2d::Sprite* const Sprite = cocos2d::Sprite::createWithSpriteFrameName(Item.Frame);
		if (!Sprite)
		{
			continue;
		}
		const float Scale = Item.SizeTiles * Placed.Scale * TileSize / Sprite->getContentSize().width;
		const bool bStanding = Item.bUpright || Item.Group != model::DecorGroup::Ground;
		const float Y = (static_cast<float>(InRows) - Placed.Row) * TileSize;
		const cocos2d::Vec2 Anchor(0.5f, bStanding ? StandingAnchorY : 0.5f);
		const cocos2d::Vec2 Position(Placed.Column * TileSize, Y);
		if (Item.bTinted)
		{
			Sprite->setColor(cocos2d::Color3B(Tint[0], Tint[1], Tint[2]));
		}
		if (Item.Group != model::DecorGroup::Feet)
		{
			// The contact shadow is its own sprite: it works the same on snow and on dark soil.
			if (cocos2d::Sprite* const Shadow = cocos2d::Sprite::createWithSpriteFrameName(Item.Frame))
			{
				const float Offset = Shadow->getContentSize().height * Scale * ShadowOffsetShare;
				Shadow->setColor(cocos2d::Color3B::BLACK);
				Shadow->setOpacity(ShadowOpacity);
				Shadow->setAnchorPoint(Anchor);
				Shadow->setScale(Placed.bFlip ? -Scale : Scale, Scale);
				Shadow->setRotation(Placed.Rotation);
				Shadow->setPosition(Position + cocos2d::Vec2(Offset, -Offset));
				addChild(Shadow, -static_cast<int>(Y) * 2 - 1);
			}
		}
		Sprite->setAnchorPoint(Anchor);
		Sprite->setScale(Placed.bFlip ? -Scale : Scale, Scale);
		Sprite->setRotation(Placed.Rotation);
		Sprite->setPosition(Position);
		addChild(Sprite, -static_cast<int>(Y) * 2);
	}
}
} // namespace game::view::cocos
