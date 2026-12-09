#include "ui/DecorLayer.h"

#include <algorithm>

#include "core/GameConstants.h"

namespace game::view::cocos
{
namespace
{
	constexpr float StandingAnchorY = 0.1f;
	constexpr GLubyte PatchOpacity = 170;
	constexpr float ObjectHeightShare = 0.3f; // object height in tiles, as a share of its width
}

DecorLayer* DecorLayer::Create(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, const int InRows, const cocos2d::Vec2& InShadowPerTile, const float InShadowOpacity)
{
	DecorLayer* const Layer = new DecorLayer();
	Layer->Build(InSettings, InSprites, InRows, InShadowPerTile, InShadowOpacity);
	if (Layer->getChildrenCount() == 0)
	{
		delete Layer;
		return nullptr;
	}
	Layer->autorelease();
	return Layer;
}

void DecorLayer::Build(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, const int InRows, const cocos2d::Vec2& InShadowPerTile, const float InShadowOpacity)
{
	init();
	const TArray<model::DecorItemDef>& Items = InSettings.GetItems();
	const std::uint8_t* const Tint = InSettings.GetTint();
	for (const model::DecorSprite& Placed : InSprites)
	{
		const model::DecorItemDef& Item = Items[static_cast<std::size_t>(Placed.Item)];
		cocos2d::Sprite* const Sprite = cocos2d::Sprite::createWithSpriteFrameName(Item.Frame);
		if (!Sprite)
		{
			continue;
		}
		const float Scale = Item.SizeTiles * Placed.Scale * TileSize / Sprite->getContentSize().width;
		const bool bStanding = Item.bUpright;
		const float Y = (static_cast<float>(InRows) - Placed.Row) * TileSize;
		const cocos2d::Vec2 Anchor(0.5f, bStanding ? StandingAnchorY : 0.5f);
		const cocos2d::Vec2 Position(Placed.Column * TileSize, Y);
		if (Item.bTinted)
		{
			Sprite->setColor(cocos2d::Color3B(Tint[0], Tint[1], Tint[2]));
		}
		if (!Item.Under.empty())
		{
			// the stalk and leaves a flower head grows from: drawn first, a little wider than the head
			if (cocos2d::Sprite* const Base = cocos2d::Sprite::createWithSpriteFrameName(Item.Under))
			{
				const float BaseScale = Item.SizeTiles * Placed.Scale * 2.6f * TileSize / Base->getContentSize().width;
				Base->setAnchorPoint(cocos2d::Vec2(0.5f, StandingAnchorY));
				Base->setScale(Placed.bFlip ? -BaseScale : BaseScale, BaseScale);
				Base->setPosition(Position);
				addChild(Base, -static_cast<int>(Y) * 2 - 1);
			}
		}
		const bool bDecal = Item.Group == model::DecorGroup::Patch || Item.Group == model::DecorGroup::Prep;
		if (!bDecal)
		{
			// The contact shadow is its own sprite: it works the same on snow and on dark soil.
			if (cocos2d::Sprite* const Shadow = cocos2d::Sprite::createWithSpriteFrameName(Item.Frame))
			{
				// The same light as for tanks and walls, but the object is low: a standing tuft casts a short, flat shadow that starts at its
				// foot (squashed along the ground), a flat stone a thin rim; nothing floats away from the object.
				const cocos2d::Vec2 Fall = InShadowPerTile * (Item.SizeTiles * Placed.Scale * ObjectHeightShare);
				Shadow->setColor(cocos2d::Color3B::BLACK);
				Shadow->setOpacity(static_cast<GLubyte>(std::clamp(InShadowOpacity, 0.0f, 1.0f) * 255.0f));
				if (bStanding)
				{
					Shadow->setAnchorPoint(cocos2d::Vec2(0.5f, StandingAnchorY));
					Shadow->setScale((Placed.bFlip ? -Scale : Scale) * 1.05f, Scale * 0.5f);
					Shadow->setOpacity(static_cast<GLubyte>(std::clamp(InShadowOpacity * 0.75f, 0.0f, 1.0f) * 255.0f));
					Shadow->setSkewX(Fall.x != 0.0f ? -Fall.x / std::max(1.0f, std::abs(Fall.y)) * 20.0f : 0.0f);
					Shadow->setPosition(Position + Fall * 0.5f);
				}
				else
				{
					Shadow->setAnchorPoint(Anchor);
					Shadow->setScale(Placed.bFlip ? -Scale : Scale, Scale);
					Shadow->setRotation(Placed.Rotation);
					Shadow->setPosition(Position + Fall * 0.5f);
				}
				addChild(Shadow, -static_cast<int>(Y) * 2 - 1);
			}
		}
		if (bDecal)
		{
			// a decal: no shadow, soft, below every other decor sprite (the prepared ground above the big patches)
			Sprite->setOpacity(Item.Group == model::DecorGroup::Prep ? 255 : PatchOpacity);
			Sprite->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
			Sprite->setScale(Placed.bFlip ? -Scale : Scale, Scale);
			Sprite->setRotation(Placed.Rotation);
			Sprite->setPosition(Position);
			addChild(Sprite, Item.Group == model::DecorGroup::Prep ? -999000 : -1000000);
			continue;
		}
		Sprite->setAnchorPoint(Anchor);
		Sprite->setSkewX(bStanding ? Placed.Rotation * 0.3f : 0.0f);
		Sprite->setScale(Placed.bFlip ? -Scale : Scale, Scale);
		Sprite->setRotation(Placed.Rotation);
		Sprite->setPosition(Position);
		addChild(Sprite, -static_cast<int>(Y) * 2);
	}
}
} // namespace game::view::cocos
