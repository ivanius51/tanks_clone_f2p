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
		const bool bBig = Item.Group == model::DecorGroup::Big;
		const model::DecorGrounding& Ground = InSettings.GetGrounding();
		const int ShadowZ = -static_cast<int>(Y) * 2 - 1;
		const float SpriteHeight = Sprite->getContentSize().height * Scale;
		cocos2d::Vec2 FootPosition = Position;
		if (bBig)
		{
			// bottom centre of the visible pixels (the frames are cropped to them) is the pivot; the visual centre stays where it was
			FootPosition.y = Position.y - SpriteHeight * (bStanding ? StandingAnchorY : 0.5f);
		}
		// A shadow is a dark copy of the sprite's own silhouette on the same bottom-centre pivot, layered slightly larger for softness: it overlaps the object, so no strip of bright ground shows between them.
		const auto Silhouette = [&](const float InScaleX, const float InScaleY, const float InSkew, const float InOffsetY, const float InOpacity, const int InLayers, const float InGrow)
		{
			for (int Layer = 0; Layer < InLayers; ++Layer)
			{
				if (cocos2d::Sprite* const Copy = cocos2d::Sprite::createWithSpriteFrameName(Item.Frame))
				{
					const float Grow = 1.0f + InGrow * static_cast<float>(Layer);
					const float Fade = 1.4f - 0.4f * static_cast<float>(Layer) / static_cast<float>(std::max(1, InLayers - 1));
					Copy->setColor(cocos2d::Color3B(24, 14, 8));
					Copy->setOpacity(static_cast<GLubyte>(std::clamp(255.0f * InOpacity / static_cast<float>(InLayers) * Fade, 0.0f, 255.0f)));
					Copy->setAnchorPoint(cocos2d::Vec2(0.5f, 0.0f));
					Copy->setScale((Placed.bFlip ? -Scale : Scale) * InScaleX * Grow, Scale * InScaleY * Grow);
					Copy->setSkewX(InSkew);
					Copy->setPosition(FootPosition.x, FootPosition.y + InOffsetY);
					addChild(Copy, ShadowZ);
				}
			}
		};
		if (!bDecal && bBig)
		{
			// the cast shadow is pinned to the lowest visible row, squashed and skewed: it leans out to the lower right and nothing sticks out on the left
			Silhouette(1.0f, Ground.CastSquash * Ground.Squash, Ground.CastSkew, -SpriteHeight * Ground.Squash * 0.07f, Ground.Cast, 3, 0.03f);
			// the contact shadow is darkest right at the lowest pixel row and fades downward only
			const float Weights[4] = { 0.5f, 0.3f, 0.18f, 0.1f };
			for (int Step = 0; Step < 4; ++Step)
			{
				Silhouette(1.04f, Ground.ContactHeight * 1.1f * Ground.Squash, 0.0f, SpriteHeight * Ground.Squash * (0.06f - 0.035f * static_cast<float>(Step)), Ground.Contact * Weights[Step], 1, 0.0f);
			}
		}
		else if (!bDecal && Ground.SmallDarken > 0.0f)
		{
			Silhouette(1.12f, 1.12f, 0.0f, -1.0f, Ground.SmallDarken, 2, 0.08f);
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
		if (bBig)
		{
			Sprite->setAnchorPoint(cocos2d::Vec2(0.5f, 0.0f));
			Sprite->setScale(Placed.bFlip ? -Scale : Scale, Scale * Ground.Squash);
			Sprite->setPosition(FootPosition);
			addChild(Sprite, -static_cast<int>(Y) * 2);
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
