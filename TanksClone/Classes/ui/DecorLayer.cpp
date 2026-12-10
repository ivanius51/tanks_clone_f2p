#include "ui/DecorLayer.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/GameConstants.h"

namespace game::view::cocos
{
namespace
{
	// A wide soft ellipse (white, alpha falling off toward the rim): the soft dark bed under airy piles is drawn with it.
	cocos2d::Texture2D* GetSoftEllipse()
	{
		static cocos2d::Texture2D* Texture = nullptr;
		if (!Texture)
		{
			constexpr int Size = 64;
			std::vector<std::uint8_t> Pixels(static_cast<std::size_t>(Size * Size * 4), 255);
			for (int Y = 0; Y < Size; ++Y)
			{
				for (int X = 0; X < Size; ++X)
				{
					const float Dx = (static_cast<float>(X) + 0.5f) / Size * 2.0f - 1.0f;
					const float Dy = (static_cast<float>(Y) + 0.5f) / Size * 2.0f - 1.0f;
					const float T = std::clamp(1.0f - std::sqrt(Dx * Dx + Dy * Dy), 0.0f, 1.0f);
					Pixels[static_cast<std::size_t>(Y * Size + X) * 4 + 3] = static_cast<std::uint8_t>(T * T * (3.0f - 2.0f * T) * 255.0f);
				}
			}
			Texture = new cocos2d::Texture2D();
			Texture->initWithData(Pixels.data(), static_cast<ssize_t>(Pixels.size()), cocos2d::Texture2D::PixelFormat::RGBA8888, Size, Size, cocos2d::Size(static_cast<float>(Size), static_cast<float>(Size)));
		}
		return Texture;
	}

	constexpr float StandingAnchorY = 0.1f;
	constexpr float ObjectHeightShare = 0.3f; // object height in tiles, as a share of its width
}

DecorLayer* DecorLayer::Create(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, const int InRows, const cocos2d::Vec2& InShadowPerTile, const float InShadowOpacity, const cocos2d::Vec2& InBakedFall, const cocos2d::Vec2& InSunFall, const DecorPass InPass)
{
	DecorLayer* const Layer = new DecorLayer();
	Layer->Build(InSettings, InSprites, InRows, InShadowPerTile, InShadowOpacity, InBakedFall, InSunFall, InPass);
	if (Layer->getChildrenCount() == 0)
	{
		delete Layer;
		return nullptr;
	}
	Layer->autorelease();
	return Layer;
}

void DecorLayer::Build(const model::DecorSettings& InSettings, const TArray<model::DecorSprite>& InSprites, const int InRows, const cocos2d::Vec2& InShadowPerTile, const float InShadowOpacity, const cocos2d::Vec2& InBakedFall, const cocos2d::Vec2& InSunFall, const DecorPass InPass)
{
	init();
	const TArray<model::DecorItemDef>& Items = InSettings.GetItems();
	const std::uint8_t* const Tint = InSettings.GetTint();
	for (const model::DecorSprite& Placed : InSprites)
	{
		const model::DecorItemDef& Item = Items[static_cast<std::size_t>(Placed.Item)];
		if ((InPass == DecorPass::Big && Item.Group != model::DecorGroup::Big) || (InPass == DecorPass::Small && Item.Group == model::DecorGroup::Big))
		{
			continue;
		}
		cocos2d::Sprite* const Sprite = cocos2d::Sprite::createWithSpriteFrameName(Item.Frame);
		if (!Sprite)
		{
			continue;
		}
		const float Scale = Item.SizeTiles * Placed.Scale * TileSize / Sprite->getContentSize().width;
		const bool bStanding = Item.bUpright;
		const float Y = (static_cast<float>(InRows) - Placed.Row) * TileSize;
		const cocos2d::Vec2 Anchor(0.5f, bStanding ? StandingAnchorY : 0.5f);
		const cocos2d::Vec2 Position(Placed.Column * TileSize, Y + Item.Lift * TileSize);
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
				Base->setPosition(Position.x, Position.y - Item.Lift * TileSize); // the leaves stay on the ground, the head stands up
				addChild(Base, -static_cast<int>(Y) * 2 - 1);
			}
		}
		const bool bDecal = Item.Group == model::DecorGroup::Patch || Item.Group == model::DecorGroup::Prep;
		const bool bBig = Item.Group == model::DecorGroup::Big;
		const model::DecorGrounding& Ground = InSettings.GetGrounding();
		const int ShadowZ = -static_cast<int>(Y) * 2 - 1;
		const float SpriteHeight = Sprite->getContentSize().height * Scale;
		const std::uint8_t* const ShadowColor = Item.bShadowColor ? Item.ShadowColor : Ground.ShadowColor;
		cocos2d::Vec2 FootPosition = Position;
		if (!bBig)
		{
			// a small object's shadow stands on its lowest pixel row too (not on its centre: that lifted the shadow under the sprite and the object floated)
			FootPosition.y = Position.y - SpriteHeight * (bStanding ? StandingAnchorY : 0.5f);
		}
		if (bBig)
		{
			// bottom centre of the visible pixels (the frames are cropped to them) is the pivot; the visual centre stays where it was
			FootPosition.y = Position.y - SpriteHeight * (bStanding ? StandingAnchorY : 0.5f) - SpriteHeight * Item.Sink;
		}
		// A shadow is a dark copy of the sprite's own silhouette on the same bottom-centre pivot, layered slightly larger for softness: it overlaps the object, so no strip of bright ground shows between them.
		const std::string BakedShadow = Item.Frame + "_sh";
		const std::string BakedContact = Item.Frame + "_sc"; // the soft silhouette baked into the atlas: no hairlines when squashed or sheared
		const bool bBaked = bBig && cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(BakedShadow) != nullptr;
		const auto Silhouette = [&](const bool bContactShape, const float InScaleX, const float InScaleY, const float InSkew, const float InOffsetY, const float InOpacity, const int InLayers, const float InGrow, const float InOffsetX = 0.0f, const float InRotation = 0.0f)
		{
			for (int Layer = 0; Layer < InLayers; ++Layer)
			{
				if (cocos2d::Sprite* const Copy = cocos2d::Sprite::createWithSpriteFrameName(bBaked ? (bContactShape ? BakedContact : BakedShadow) : Item.Frame))
				{
					const float Grow = 1.0f + InGrow * static_cast<float>(Layer);
					const float Fade = 1.4f - 0.4f * static_cast<float>(Layer) / static_cast<float>(std::max(1, InLayers - 1));
					Copy->setColor(cocos2d::Color3B(ShadowColor[0], ShadowColor[1], ShadowColor[2]));
					Copy->setOpacity(static_cast<GLubyte>(std::clamp(255.0f * InOpacity / static_cast<float>(InLayers) * Fade, 0.0f, 255.0f)));
					// a baked shadow frame has a margin around the shape; its foot line is that margin up from the bottom (the contact frame is squashed to 0.22 with it)
					const float BottomMargin = bBaked ? (Copy->getContentSize().width - Sprite->getContentSize().width) * 0.5f * (bContactShape ? 0.22f : 1.0f) : 0.0f;
					const bool bLying = !bBig && !bStanding; // a lying object turns about its centre, so does its shadow
					Copy->setAnchorPoint(bLying ? cocos2d::Vec2(0.5f, 0.5f) : cocos2d::Vec2(0.5f, BottomMargin / Copy->getContentSize().height));
					Copy->setScale((Placed.bFlip ? -Scale : Scale) * InScaleX * Grow, Scale * InScaleY * Grow * Placed.Squash);
					Copy->setSkewX(InSkew);
					Copy->setRotation(-InRotation);
					Copy->setPosition((bLying ? Position.x : FootPosition.x) + InOffsetX, (bLying ? Position.y : FootPosition.y) + InOffsetY);
					addChild(Copy, ShadowZ);
				}
			}
		};
		// a projected shadow (shadow_project.py: the 2.5D height field of the sprite thrown on the ground along the light) replaces the cast and contact copies
		const std::string BakedProjection = Item.Frame + "_pj";
		cocos2d::Sprite* const Projected = (!bDecal && bBig) ? cocos2d::Sprite::createWithSpriteFrameName(BakedProjection) : nullptr;
		if (Projected)
		{
			constexpr float PadBottom = 0.25f; // must match shadow_project.py: the base row of the sprite sits this share of its height above the bottom of the frame
			constexpr float PadTop = 0.10f;
			Projected->setColor(cocos2d::Color3B(ShadowColor[0], ShadowColor[1], ShadowColor[2]));
			Projected->setOpacity(static_cast<GLubyte>(std::clamp(215.0f * Item.CastScale, 0.0f, 255.0f)));
			Projected->setAnchorPoint(cocos2d::Vec2(0.5f, PadBottom / (1.0f + PadTop + PadBottom)));
			const float ProjectedSquash = Placed.Squash; // the frame already carries the camera tilt: another squash would bend the shadow off the wall shadow direction
			// the ground squash goes on a parent so that the turn happens on the ground plane, before the squash
			cocos2d::Node* const Ground2D = cocos2d::Node::create();
			Ground2D->setScaleY(ProjectedSquash);
			Ground2D->setPosition(FootPosition);
			// on the ground plane (before the squash) the shadow is stretched only along its own direction, and the whole frame turned to the sun
			const cocos2d::Vec2 Baked(InBakedFall.x, InBakedFall.y / ProjectedSquash);
			const cocos2d::Vec2 Sun(InSunFall.x, InSunFall.y / ProjectedSquash);
			float TurnDeg = 0.0f;
			float AxisDeg = 0.0f;
			float Length = 1.0f;
			if (Baked.getLength() > 0.0001f && Sun.getLength() > 0.0001f)
			{
				AxisDeg = CC_RADIANS_TO_DEGREES(std::atan2(Baked.y, Baked.x));
				TurnDeg = CC_RADIANS_TO_DEGREES(std::atan2(Sun.y, Sun.x)) - AxisDeg;
				Length = std::clamp(Sun.getLength() / Baked.getLength(), 0.6f, 3.0f) * 0.85f; // a little shorter: the long shadow looked too long
			}
			cocos2d::Node* const Turn = cocos2d::Node::create();
			Turn->setRotation(-TurnDeg);
			Ground2D->addChild(Turn);
			cocos2d::Node* const Stretch = cocos2d::Node::create();
			// the stretch pivots at the back of the shadow (about the object's own half width behind the foot), so it grows forward only and nothing spreads behind the object
			const float Back = 0.5f * Projected->getContentSize().width * Scale / 1.7f;
			const cocos2d::Vec2 Axis(std::cos(CC_DEGREES_TO_RADIANS(AxisDeg)), std::sin(CC_DEGREES_TO_RADIANS(AxisDeg)));
			Stretch->setRotation(-AxisDeg);
			Stretch->setScaleX(Length);
			Stretch->setPosition(-Axis * Back);
			Turn->addChild(Stretch);
			Projected->setScale(Scale);
			Projected->setRotation(AxisDeg);
			Projected->setPosition(Back, 0.0f);
			Stretch->addChild(Projected);
			if (Length > 1.05f)
			{
				// a longer shadow keeps the tight contact of the short one at the foot
				const GLubyte Full = Projected->getOpacity();
				Projected->setOpacity(static_cast<GLubyte>(Full * 0.65f));
				if (cocos2d::Sprite* const Contact = cocos2d::Sprite::createWithSpriteFrameName(BakedProjection))
				{
					Contact->setColor(Projected->getColor());
					Contact->setOpacity(static_cast<GLubyte>(Full * 0.5f));
					Contact->setAnchorPoint(Projected->getAnchorPoint());
					Contact->setScale(Scale);
					Turn->addChild(Contact);
				}
			}
			// the light comes from behind on the left: a shadow never shows above the foot of its object, only below and beside it
			const float ReachX = Sprite->getContentSize().width * Scale * 8.0f;
			const float ReachY = SpriteHeight * 10.0f;
			cocos2d::ClippingRectangleNode* const Clip = cocos2d::ClippingRectangleNode::create(cocos2d::Rect(FootPosition.x - ReachX, FootPosition.y - ReachY, ReachX * 2.0f, ReachY + SpriteHeight * 0.1f));
			Clip->addChild(Ground2D);
			addChild(Clip, ShadowZ);
		}
		else if (!bDecal && bBig)
		{
			// the cast shadow is pinned to the lowest visible row, squashed and skewed: it leans out to the lower right and nothing sticks out on the left
			const float CastSquash = Item.CastSquash > 0.0f ? Item.CastSquash : Ground.CastSquash;
			Silhouette(false, 1.0f, CastSquash * Ground.Squash, Ground.CastSkew, SpriteHeight * Ground.Squash * (Item.CastLift - 0.07f), Ground.Cast * Item.CastScale * (bBaked ? 1.5f : 1.0f), bBaked ? 1 : 3, 0.03f, Item.CastShift * Sprite->getContentSize().width * Scale / Scale, Item.CastRotation);
			// the contact shadow is darkest right at the lowest pixel row and fades downward only
			const float Weights[4] = { 0.5f, 0.3f, 0.18f, 0.1f };
			for (int Step = 0; Step < 4; ++Step)
			{
				Silhouette(true, Item.ContactWidth, (bBaked ? Ground.Squash : Ground.ContactHeight * 1.1f * Ground.Squash) * Item.ContactSquash, 0.0f, SpriteHeight * Ground.Squash * (0.06f + Item.ContactLift - 0.035f * static_cast<float>(Step)), Ground.Contact * Item.ContactScale * Weights[Step], 1, 0.0f);
			}
		}
		if (!bDecal && (bBig || !bStanding))
		{
			// Ambient occlusion: a soft dark ring of ground around the foot, wider than the object, so it sits in the ground instead of on it.
			if (cocos2d::Sprite* const Ring = cocos2d::Sprite::createWithTexture(GetSoftEllipse()))
			{
				const float RingWidth = Sprite->getContentSize().width * Scale * (bBig ? 1.8f : 1.9f);
				const float RingHeight = RingWidth * 0.2f * Placed.Squash * (bBig ? Ground.Squash : 1.0f); // low: it must not show above the object, the light comes from behind on the left
				Ring->setColor(cocos2d::Color3B(ShadowColor[0], ShadowColor[1], ShadowColor[2]));
				Ring->setOpacity(static_cast<GLubyte>(bBig ? 215 : 150));
				Ring->setScale(RingWidth / 64.0f, RingHeight * 1.6f / 64.0f);
				Ring->setPosition(FootPosition.x + RingWidth * 0.04f, FootPosition.y + (bBig ? 0.0f : SpriteHeight * 0.5f) - RingHeight * 0.25f);
				addChild(Ring, ShadowZ - 1);
			}
		}
		if (!Projected && !bDecal && bBig && Item.Bed > 0.0f)
		{
			// a wide, very soft dark bed right under an airy pile: its outer twigs then lie over darkened ground
			if (cocos2d::Sprite* const Bed = cocos2d::Sprite::createWithTexture(GetSoftEllipse()))
			{
				const float BedWidth = Sprite->getContentSize().width * Scale * 1.15f;
				Bed->setColor(cocos2d::Color3B(ShadowColor[0], ShadowColor[1], ShadowColor[2]));
				Bed->setOpacity(static_cast<GLubyte>(std::clamp(Item.Bed, 0.0f, 1.0f) * 255.0f));
				Bed->setScale(BedWidth / 64.0f, BedWidth * 0.3f / 64.0f);
				Bed->setPosition(FootPosition.x, FootPosition.y + BedWidth * 0.03f);
				addChild(Bed, ShadowZ);
			}
		}
		else if (!bDecal && !bBig && Ground.SmallDarken > 0.0f)
		{
			// a flat soft contact shadow squashed on the ground under the object, plus the faint halo
			if (!bStanding && InShadowOpacity > 0.0f && Sprite->getContentSize().width > 0.0f)
			{
				// A lying object (stone, stick, bone) casts the shadow of its own silhouette by the same rules as a big one: turned to the sun and stretched
				// along the shadow direction from its back, only here the silhouette is the turned sprite itself, so a stick's shadow follows the stick.
				float TurnDeg = 0.0f;
				float AxisDeg = 0.0f;
				float Length = 1.0f;
				const cocos2d::Vec2 Baked(InBakedFall.x, InBakedFall.y);
				const cocos2d::Vec2 Sun(InSunFall.x, InSunFall.y);
				if (Baked.getLength() > 0.0001f && Sun.getLength() > 0.0001f)
				{
					AxisDeg = CC_RADIANS_TO_DEGREES(std::atan2(Baked.y, Baked.x));
					TurnDeg = CC_RADIANS_TO_DEGREES(std::atan2(Sun.y, Sun.x)) - AxisDeg;
					Length = std::clamp(Sun.getLength() / Baked.getLength(), 0.6f, 3.0f);
				}
				const float HalfSize = std::max(Sprite->getContentSize().width, Sprite->getContentSize().height) * Scale * 0.5f;
				const float Reach = 1.0f + 0.12f * std::min(Length, 2.0f); // a low object: its shadow lies right under it, only slightly longer
				cocos2d::Node* const Ground2D = cocos2d::Node::create();
				Ground2D->setScaleY(Placed.Squash);
				Ground2D->setPosition(Position);
				cocos2d::Node* const Turn = cocos2d::Node::create();
				Turn->setRotation(-TurnDeg);
				Ground2D->addChild(Turn);
				cocos2d::Node* const Stretch = cocos2d::Node::create();
				const cocos2d::Vec2 Axis(std::cos(CC_DEGREES_TO_RADIANS(AxisDeg)), std::sin(CC_DEGREES_TO_RADIANS(AxisDeg)));
				Stretch->setRotation(-AxisDeg);
				Stretch->setScaleX(Reach);
				Stretch->setPosition(-Axis * HalfSize);
				Turn->addChild(Stretch);
				for (int Layer = 0; Layer < 2; ++Layer)
				{
					if (cocos2d::Sprite* const Copy = cocos2d::Sprite::createWithSpriteFrameName(Item.Frame))
					{
						Copy->setColor(cocos2d::Color3B(ShadowColor[0], ShadowColor[1], ShadowColor[2]));
						Copy->setOpacity(static_cast<GLubyte>(std::clamp(255.0f * InShadowOpacity * (Layer == 0 ? 0.55f : 0.3f), 0.0f, 255.0f)));
						Copy->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
						Copy->setScale((Placed.bFlip ? -Scale : Scale) * (1.0f + 0.06f * static_cast<float>(Layer)), Scale * (1.0f + 0.06f * static_cast<float>(Layer)));
						Copy->setRotation(Placed.Rotation + TurnDeg + AxisDeg);
						Copy->setPosition(HalfSize, 0.5f);
						Stretch->addChild(Copy);
					}
				}
				addChild(Ground2D, ShadowZ);
			}
			Silhouette(false, 1.1f, bStanding ? 0.35f : 1.0f, 0.0f, bStanding ? -0.5f : -1.0f, std::min(1.0f, Ground.SmallDarken * (bStanding ? 2.2f : 1.0f)), 2, 0.06f, 0.0f, bStanding ? 0.0f : -Placed.Rotation);
			Silhouette(false, 1.12f, 1.12f, 0.0f, -1.0f, Ground.SmallDarken * 0.6f, 2, 0.08f);
		}
		if (bDecal)
		{
			// a decal: no shadow, soft, below every other decor sprite (the prepared ground above the big patches)
			Sprite->setOpacity(Item.Group == model::DecorGroup::Prep ? 255 : static_cast<GLubyte>(std::clamp(Ground.PatchOpacity, 0.0f, 1.0f) * 255.0f));
			if (Item.Group != model::DecorGroup::Prep)
			{
				Sprite->setColor(cocos2d::Color3B(Ground.PatchColor[0], Ground.PatchColor[1], Ground.PatchColor[2]));
			}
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
			Sprite->setScale(Placed.bFlip ? -Scale : Scale, Scale * Ground.Squash * Placed.Squash);
			Sprite->setPosition(FootPosition.x, FootPosition.y - SpriteHeight * 0.03f); // sunk a little into the ground
			addChild(Sprite, -static_cast<int>(Y) * 2);
			// sunk into the ground: a soft dark lip over the lowest edge of the sprite
			if (cocos2d::Sprite* const Lip = cocos2d::Sprite::createWithTexture(GetSoftEllipse()))
			{
				const float LipWidth = Sprite->getContentSize().width * Scale * 0.95f;
				Lip->setColor(cocos2d::Color3B(ShadowColor[0], ShadowColor[1], ShadowColor[2]));
				Lip->setOpacity(80);
				Lip->setScale(LipWidth / 64.0f, LipWidth * 0.2f / 64.0f);
				Lip->setPosition(FootPosition.x, FootPosition.y + LipWidth * 0.02f);
				addChild(Lip, -static_cast<int>(Y) * 2 + 1);
			}
			continue;
		}
		Sprite->setAnchorPoint(Anchor);
		Sprite->setSkewX(bStanding ? Placed.Rotation * 0.3f : 0.0f);
		Sprite->setScale(Placed.bFlip ? -Scale : Scale, Scale * Placed.Squash);
		Sprite->setRotation(Placed.Rotation);
		Sprite->setPosition(Position);
		addChild(Sprite, -static_cast<int>(Y) * 2);
	}
}
} // namespace game::view::cocos
