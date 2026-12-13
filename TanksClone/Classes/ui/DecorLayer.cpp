#include "ui/DecorLayer.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <vector>

#include "core/GameConstants.h"

namespace game::view::cocos
{
namespace
{
	// The rim of a shallow pit (like the blast crater rim in Effects.cpp): a soft dark ring, open toward +x.
	// Turned so the open side looks along the shadow, it darkens the ground on the sun side of a bush: the bush sits in a dip.
	cocos2d::Texture2D* GetPitRim()
	{
		static cocos2d::Texture2D* Texture{ nullptr };
		if (!Texture)
		{
			constexpr int Size{ 128 };
			std::vector<std::uint8_t> Pixels(static_cast<std::size_t>(Size * Size * 4), 255);
			const auto Smooth = [](const float InEdge0, const float InEdge1, const float InX)
			{
				const float T = std::clamp((InX - InEdge0) / (InEdge1 - InEdge0), 0.0f, 1.0f);
				return T * T * (3.0f - 2.0f * T);
			};
			for (int Y = 0; Y < Size; ++Y)
			{
				for (int X = 0; X < Size; ++X)
				{
					const float U{ (static_cast<float>(X) + 0.5f) / Size - 0.5f };
					const float V{ (static_cast<float>(Y) + 0.5f) / Size - 0.5f };
					const float Outer{ 1.0f - Smooth(0.36f, 0.5f, std::sqrt(U * U + V * V)) };
					const float Inner{ 1.0f - Smooth(0.24f, 0.4f, std::sqrt((U - 0.1f) * (U - 0.1f) + V * V)) };
					Pixels[static_cast<std::size_t>(Y * Size + X) * 4 + 3] = static_cast<std::uint8_t>(std::clamp(Outer * (1.0f - Inner), 0.0f, 1.0f) * 255.0f);
				}
			}
			Texture = new cocos2d::Texture2D();
			Texture->initWithData(Pixels.data(), static_cast<ssize_t>(Pixels.size()), cocos2d::Texture2D::PixelFormat::RGBA8888, Size, Size, cocos2d::Size(static_cast<float>(Size), static_cast<float>(Size)));
		}
		return Texture;
	}

	// A wide soft ellipse (white, alpha falling off toward the rim): the soft dark bed under airy piles is drawn with it.
	cocos2d::Texture2D* GetSoftEllipse()
	{
		static cocos2d::Texture2D* Texture{ nullptr };
		if (!Texture)
		{
			constexpr int Size{ 64 };
			std::vector<std::uint8_t> Pixels(static_cast<std::size_t>(Size * Size * 4), 255);
			for (int Y = 0; Y < Size; ++Y)
			{
				for (int X = 0; X < Size; ++X)
				{
					const float Dx{ (static_cast<float>(X) + 0.5f) / Size * 2.0f - 1.0f };
					const float Dy{ (static_cast<float>(Y) + 0.5f) / Size * 2.0f - 1.0f };
					const float T{ std::clamp(1.0f - std::sqrt(Dx * Dx + Dy * Dy), 0.0f, 1.0f) };
					Pixels[static_cast<std::size_t>(Y * Size + X) * 4 + 3] = static_cast<std::uint8_t>(T * T * (3.0f - 2.0f * T) * 255.0f);
				}
			}
			Texture = new cocos2d::Texture2D();
			Texture->initWithData(Pixels.data(), static_cast<ssize_t>(Pixels.size()), cocos2d::Texture2D::PixelFormat::RGBA8888, Size, Size, cocos2d::Size(static_cast<float>(Size), static_cast<float>(Size)));
		}
		return Texture;
	}

	constexpr float StandingAnchorY{ 0.1f };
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
	BakedFall = InBakedFall;
	BendLook = InSettings.GetBend();
	SunFall = InSunFall;
	const TArray<model::DecorItemDef>& Items{ InSettings.GetItems() };
	const std::uint8_t* const Tint = InSettings.GetTint();
	for (const model::DecorSprite& Placed : InSprites)
	{
		const model::DecorItemDef& Item{ Items[static_cast<std::size_t>(Placed.Item)] };
		const bool bIsBig{ Item.Group == model::DecorGroup::Big };
		const bool bSolid{ !Item.Blocks.IsEmpty() };
		if ((InPass == DecorPass::Big && !(bIsBig && bSolid)) || (InPass == DecorPass::Plants && !(bIsBig && !bSolid)) || (InPass == DecorPass::Small && bIsBig))
		{
			continue;
		}
		cocos2d::Sprite* const Sprite = cocos2d::Sprite::createWithSpriteFrameName(Item.Frame);
		if (!Sprite)
		{
			continue;
		}
		const float Scale{ Item.SizeTiles * Placed.Scale * TileSize / Sprite->getContentSize().width };
		const bool bStanding{ Item.bUpright };
		const float Y{ (static_cast<float>(InRows) - Placed.Row) * TileSize };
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
				const float BaseScale{ Item.SizeTiles * Placed.Scale * 2.6f * TileSize / Base->getContentSize().width };
				Base->setAnchorPoint(cocos2d::Vec2(0.5f, StandingAnchorY));
				Base->setScale(Placed.bFlip ? -BaseScale : BaseScale, BaseScale);
				Base->setPosition(Position.x, Position.y - Item.Lift * TileSize); // the leaves stay on the ground, the head stands up
				addChild(Base, -static_cast<int>(Y) * 2 - 1);
			}
		}
		const bool bDecal{ Item.Group == model::DecorGroup::Patch || Item.Group == model::DecorGroup::Prep };
		const bool bBig{ Item.Group == model::DecorGroup::Big };
		const model::DecorGrounding& Ground{ InSettings.GetGrounding() };
		const int ShadowZ{ -static_cast<int>(Y) * 2 - 1 };
		const float SpriteHeight{ Sprite->getContentSize().height * Scale };
		const std::uint8_t* const ShadowColor = Item.bShadowColor ? Item.ShadowColor : Ground.ShadowColor;
		cocos2d::Vec2 FootPosition{ Position };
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
		const std::string BakedShadow{ Item.Frame + "_sh" };
		const std::string BakedContact{ Item.Frame + "_sc" }; // the soft silhouette baked into the atlas: no hairlines when squashed or sheared
		const bool bBaked{ bBig && cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(BakedShadow) != nullptr };
		const auto Silhouette = [&](const bool bContactShape, const float InScaleX, const float InScaleY, const float InSkew, const float InOffsetY, const float InOpacity, const int InLayers, const float InGrow, const float InOffsetX = 0.0f, const float InRotation = 0.0f)
		{
			for (int Layer = 0; Layer < InLayers; ++Layer)
			{
				if (cocos2d::Sprite* const Copy = cocos2d::Sprite::createWithSpriteFrameName(bBaked ? (bContactShape ? BakedContact : BakedShadow) : Item.Frame))
				{
					const float Grow{ 1.0f + InGrow * static_cast<float>(Layer) };
					const float Fade{ 1.4f - 0.4f * static_cast<float>(Layer) / static_cast<float>(std::max(1, InLayers - 1)) };
					Copy->setColor(cocos2d::Color3B(ShadowColor[0], ShadowColor[1], ShadowColor[2]));
					Copy->setOpacity(static_cast<GLubyte>(std::clamp(255.0f * InOpacity / static_cast<float>(InLayers) * Fade, 0.0f, 255.0f)));
					// a baked shadow frame has a margin around the shape; its foot line is that margin up from the bottom (the contact frame is squashed to 0.22 with it)
					const float BottomMargin{ bBaked ? (Copy->getContentSize().width - Sprite->getContentSize().width) * 0.5f * (bContactShape ? 0.22f : 1.0f) : 0.0f };
					const bool bLying{ !bBig && !bStanding }; // a lying object turns about its centre, so does its shadow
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
		// the live shadow: the object's own soft silhouette projected from the current sun (it carries its contact oval too)
		const std::string SoftFrame{ Item.Frame + "_ss" };
		const bool bLive{ !bDecal && bBig && Item.Shadow.Kind != model::DecorShadowKind::None && cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(SoftFrame) != nullptr };
		if (bLive)
		{
			LiveShadow Live;
			Live.Holder = cocos2d::Node::create();
			Live.Holder->setPosition(FootPosition.x, FootPosition.y - SpriteHeight * 0.03f); // the sprite's own (sunk) bottom row
			addChild(Live.Holder, ShadowZ);
			Live.Shape = Item.Shadow;
			Live.SoftFrame = SoftFrame;
			Live.PictureSize = Sprite->getContentSize();
			Live.Scale = Scale;
			Live.Squash = Ground.Squash * Placed.Squash;
			Live.Color = cocos2d::Color3B(ShadowColor[0], ShadowColor[1], ShadowColor[2]);
			Live.Strength = Item.CastScale;
			BuildLive(Live);
			LiveShadows.PushBack(Live);
		}
		const std::string BakedProjection{ Item.Frame + "_pj" };
		cocos2d::Sprite* const Projected = (!bDecal && bBig && !bLive) ? cocos2d::Sprite::createWithSpriteFrameName(BakedProjection) : nullptr;
		if (Projected)
		{
			constexpr float PadBottom{ 0.7f }; // must match shadow_project.py NEW_PAD_*: the base row of the sprite sits this share of its height above the bottom of the frame
			constexpr float PadTop{ 0.3f };
			constexpr float PadX{ 0.6f };
			Projected->setColor(cocos2d::Color3B(ShadowColor[0], ShadowColor[1], ShadowColor[2]));
			Projected->setOpacity(static_cast<GLubyte>(std::clamp(255.0f * Item.CastScale, 0.0f, 255.0f))); // the frame carries its own strength and the dark contact oval
			Projected->setAnchorPoint(cocos2d::Vec2(0.5f, PadBottom / (1.0f + PadTop + PadBottom)));
			const float ProjectedSquash{ Ground.Squash * Placed.Squash }; // exactly the sprite's own squash: the frame is drawn in the sprite's picture space, so both must shrink alike
			// the ground squash goes on a parent so that the turn happens on the ground plane, before the squash
			cocos2d::Node* const Ground2D = cocos2d::Node::create();
			Ground2D->setScaleY(ProjectedSquash);
			Ground2D->setPosition(FootPosition.x, FootPosition.y - SpriteHeight * 0.03f); // on the sprite's own (sunk) bottom row
			// on the ground plane (before the squash) the shadow is stretched only along its own direction, and the whole frame turned to the sun
			const cocos2d::Vec2 Baked(InBakedFall.x, InBakedFall.y / ProjectedSquash);
			const cocos2d::Vec2 Sun(InSunFall.x, InSunFall.y / ProjectedSquash);
			float TurnDeg{ 0.0f };
			float AxisDeg{ 0.0f };
			float Length{ 1.0f };
			if (Baked.getLength() > 0.0001f && Sun.getLength() > 0.0001f)
			{
				AxisDeg = CC_RADIANS_TO_DEGREES(std::atan2(Baked.y, Baked.x));
				TurnDeg = CC_RADIANS_TO_DEGREES(std::atan2(Sun.y, Sun.x)) - AxisDeg;
				Length = std::clamp(Sun.getLength() / Baked.getLength(), 0.6f, 3.0f);
			}
			cocos2d::Node* const Turn = cocos2d::Node::create();
			Turn->setRotation(-TurnDeg);
			Ground2D->addChild(Turn);
			cocos2d::Node* const Stretch = cocos2d::Node::create();
			// the stretch pivots at the back of the shadow (about the object's own half width behind the foot), so it grows forward only and nothing spreads behind the object
			const float Back{ 0.5f * Projected->getContentSize().width * Scale / (1.0f + 2.0f * PadX) };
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
				const GLubyte Full{ Projected->getOpacity() };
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
			addChild(Ground2D, ShadowZ);
		}
		else if (!bDecal && bBig && !bLive)
		{
			// the cast shadow is pinned to the lowest visible row, squashed and skewed: it leans out to the lower right and nothing sticks out on the left
			const float CastSquash{ Item.CastSquash > 0.0f ? Item.CastSquash : Ground.CastSquash };
			Silhouette(false, 1.0f, CastSquash * Ground.Squash, Ground.CastSkew, SpriteHeight * Ground.Squash * (Item.CastLift - 0.07f), Ground.Cast * Item.CastScale * (bBaked ? 1.5f : 1.0f), bBaked ? 1 : 3, 0.03f, Item.CastShift * Sprite->getContentSize().width * Scale / Scale, Item.CastRotation);
			// the contact shadow is darkest right at the lowest pixel row and fades downward only
			const float Weights[4] = { 0.5f, 0.3f, 0.18f, 0.1f };
			for (int Step = 0; Step < 4; ++Step)
			{
				Silhouette(true, Item.ContactWidth, (bBaked ? Ground.Squash : Ground.ContactHeight * 1.1f * Ground.Squash) * Item.ContactSquash, 0.0f, SpriteHeight * Ground.Squash * (0.06f + Item.ContactLift - 0.035f * static_cast<float>(Step)), Ground.Contact * Item.ContactScale * Weights[Step], 1, 0.0f);
			}
		}
		if (!bDecal && !Projected && !bLive && (bBig || !bStanding))
		{
			// Contact shadow: a small, almost black oval right under the object, pushed a little under its base, so it sits in the ground.
			if (cocos2d::Sprite* const Oval = cocos2d::Sprite::createWithTexture(GetSoftEllipse()))
			{
				const float OvalWidth{ Sprite->getContentSize().width * Scale * (bBig ? 0.62f : 0.8f) };
				const float OvalHeight{ OvalWidth * 0.22f * Placed.Squash };
				Oval->setColor(cocos2d::Color3B(ShadowColor[0] / 2, ShadowColor[1] / 2, ShadowColor[2] / 2));
				Oval->setOpacity(static_cast<GLubyte>(bBig ? 215 : 150));
				Oval->setScale(OvalWidth / 64.0f, OvalHeight / 64.0f);
				Oval->setPosition(FootPosition.x, FootPosition.y + (bBig ? 0.0f : SpriteHeight * 0.5f) + OvalHeight * 0.25f);
				addChild(Oval, ShadowZ);
			}
		}
		if (!Projected && !bLive && !bDecal && bBig && Item.Bed > 0.0f)
		{
			// a wide, very soft dark bed right under an airy pile: its outer twigs then lie over darkened ground
			if (cocos2d::Sprite* const Bed = cocos2d::Sprite::createWithTexture(GetSoftEllipse()))
			{
				const float BedWidth{ Sprite->getContentSize().width * Scale * 1.15f };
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
				float TurnDeg{ 0.0f };
				float AxisDeg{ 0.0f };
				float Length{ 1.0f };
				const cocos2d::Vec2 Baked(InBakedFall.x, InBakedFall.y);
				const cocos2d::Vec2 Sun(InSunFall.x, InSunFall.y);
				if (Baked.getLength() > 0.0001f && Sun.getLength() > 0.0001f)
				{
					AxisDeg = CC_RADIANS_TO_DEGREES(std::atan2(Baked.y, Baked.x));
					TurnDeg = CC_RADIANS_TO_DEGREES(std::atan2(Sun.y, Sun.x)) - AxisDeg;
					Length = std::clamp(Sun.getLength() / Baked.getLength(), 0.6f, 3.0f);
				}
				const float HalfSize{ std::max(Sprite->getContentSize().width, Sprite->getContentSize().height) * Scale * 0.5f };
				const float Reach{ 1.0f + 0.12f * std::min(Length, 2.0f) }; // a low object: its shadow lies right under it, only slightly longer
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
			if (InPass == DecorPass::Plants && (Item.Shadow.Kind == model::DecorShadowKind::Stand || Item.Shadow.Kind == model::DecorShadowKind::Tuft))
			{
				Plants.PushBack(Plant{ Sprite, Sprite->getScaleY() });
			}
			continue;
		}
		Sprite->setAnchorPoint(Anchor);
		// a flower head grows from a stalk drawn separately and not turned: turning the head alone tore the petals off the stalk
		const bool bOnStalk{ !Item.Under.empty() };
		Sprite->setSkewX(bStanding && !bOnStalk ? Placed.Rotation * 0.3f : 0.0f);
		Sprite->setScale(Placed.bFlip ? -Scale : Scale, Scale * Placed.Squash);
		Sprite->setRotation(bOnStalk ? 0.0f : Placed.Rotation);
		Sprite->setPosition(Position);
		addChild(Sprite, -static_cast<int>(Y) * 2);
	}
}
void DecorLayer::Bend(const TArray<cocos2d::Vec2>& InTanks, const float InDeltaSeconds)
{
	const float Reach{ BendLook.ReachTiles * TileSize };
	const float Follow{ std::min(1.0f, BendLook.Rate * InDeltaSeconds) };
	for (Plant& Current : Plants)
	{
		const cocos2d::Rect Box{ Current.Sprite->getBoundingBox() };
		const cocos2d::Vec2 Center(Current.Sprite->getPositionX(), Box.getMidY());
		float Press{ 0.0f };
		float Lean{ 0.0f };
		for (const cocos2d::Vec2& Tank : InTanks)
		{
			const float Distance{ Center.distance(Tank) };
			const float Share{ Reach > 0.0f ? 1.0f - Distance / Reach : 0.0f };
			if (Share > Press)
			{
				Press = Share;
				Lean = Distance > 0.0f ? (Center.x - Tank.x) / Distance * Share : 0.0f;
			}
		}
		Current.Press += (Press - Current.Press) * Follow;
		Current.Lean += (Lean - Current.Lean) * Follow;
		Current.Sprite->setSkewX(Current.Lean * BendLook.SkewDegrees);
		Current.Sprite->setScaleY(Current.ScaleY * (1.0f - Current.Press * BendLook.Squash));
	}
}

void DecorLayer::SetSunFall(const cocos2d::Vec2& InSunFall)
{
	SunFall = InSunFall;
	for (const LiveShadow& Live : LiveShadows)
	{
		Live.Holder->removeAllChildren();
		BuildLive(Live);
	}
}

void DecorLayer::BuildLive(const LiveShadow& InShadow) const
{
	// Everything is built in the sprite's own unsquashed picture space (y up from its bottom row, x from its centre), then squashed with it.
	constexpr float SoftPad{ 0.15f }; // must match shadow_project.py SOFT_PAD
	const model::DecorShadowShape& Shape{ InShadow.Shape };
	const float Width{ InShadow.PictureSize.width * InShadow.Scale };
	const float Height{ InShadow.PictureSize.height * InShadow.Scale };
	// the light: direction of the shadow on screen (y down) and its length against the default light the look was tuned for
	const cocos2d::Vec2 Fall{ SunFall.getLength() > 0.0001f ? SunFall : BakedFall };
	const float Length{ BakedFall.getLength() > 0.0001f && Fall.getLength() > 0.0001f ? Fall.getLength() / BakedFall.getLength() : 1.0f };
	const cocos2d::Vec2 Dir{ Fall.getLength() > 0.0001f ? cocos2d::Vec2(Fall.x, -Fall.y).getNormalized() : cocos2d::Vec2(0.53f, 0.85f) };
	const float UpBoost{ 1.0f + 0.9f * std::max(0.0f, -Dir.y) }; // a shadow going up hides half behind the object: longer
	cocos2d::Node* const Ground2D = cocos2d::Node::create();
	Ground2D->setScaleY(InShadow.Squash);
	InShadow.Holder->addChild(Ground2D);
	const auto Copy = [&](cocos2d::Node* const InParent, const cocos2d::Vec2& InAnchor, const cocos2d::Vec2& InPosition, const float InOpacity, const float InGrow = 1.0f, const cocos2d::Color3B* const InColor = nullptr, const int InZ = 0)
	{
		if (cocos2d::Sprite* const Silhouette = cocos2d::Sprite::createWithSpriteFrameName(InShadow.SoftFrame))
		{
			Silhouette->setColor(InColor ? *InColor : InShadow.Color);
			Silhouette->setOpacity(static_cast<GLubyte>(std::clamp(255.0f * InOpacity * InShadow.Strength, 0.0f, 255.0f)));
			Silhouette->setAnchorPoint(InAnchor);
			Silhouette->setScale(InShadow.Scale * InGrow); // a grown copy spreads its edge: softer
			Silhouette->setPosition(InPosition);
			InParent->addChild(Silhouette, InZ);
		}
	};
	// the anchor of the soft frame that lands on a point of the picture (shares, y from the bottom)
	const auto SoftAnchor = [&](const float InX, const float InY)
	{ return cocos2d::Vec2((SoftPad + InX) / (1.0f + 2.0f * SoftPad), (SoftPad + InY) / (1.0f + 2.0f * SoftPad)); };
	// a run of copies dragged from the object along the light: one soft shadow that stays attached however long it is
	const auto Drag = [&](const float InReach, const int InSteps, const float InTotal, const float InGrow = 1.0f)
	{
		const float Each = 1.0f - std::pow(1.0f - InTotal, 1.0f / static_cast<float>(InSteps));
		for (int Step = 0; Step < InSteps; ++Step)
		{
			const float T{ static_cast<float>(Step) / static_cast<float>(InSteps - 1) };
			Copy(Ground2D, SoftAnchor(0.5f, 0.0f), cocos2d::Vec2(Dir.x, -Dir.y) * InReach * T, Each, 1.0f + (InGrow - 1.0f) * T);
		}
	};
	switch (Shape.Kind)
	{
	case model::DecorShadowKind::Stand:
	case model::DecorShadowKind::Tuft:
	{
		// a point at height h over the ground line lands at x + Kx h, ground - Ky h: the silhouette flipped down and leaned along the light
		const float Kx{ 0.806f * Dir.x * Length * UpBoost * Shape.Flat };
		// a sun from the side still leaves the shadow some depth away from zero, on its own side: never a flat line
		const float Base{ 0.806f * Dir.y * Length * UpBoost };
		const float Depth{ 0.35f * (1.0f - std::abs(Dir.y)) * Length };
		const float Ky{ (Base >= 0.0f ? Base + Depth : Base - Depth) * Shape.Flat };
		cocos2d::Node* const Flip = cocos2d::Node::create();
		Flip->setPosition((Shape.X - 0.5f) * Width, Shape.Ground * Height);
		Flip->setScaleY(-Ky);
		Ground2D->addChild(Flip);
		cocos2d::Node* const Lean = cocos2d::Node::create();
		Lean->setSkewX(CC_RADIANS_TO_DEGREES(std::atan(Kx))); // x += tan(skew) * y
		Flip->addChild(Lean);
		Copy(Lean, SoftAnchor(Shape.X, Shape.Ground), cocos2d::Vec2::ZERO, 0.6f);
		break;
	}
	case model::DecorShadowKind::Lying:
	{
		const float Step{ std::max(2.0f, 0.24f * Shape.Thick * Width) };
		Copy(Ground2D, SoftAnchor(0.5f, 0.0f), cocos2d::Vec2::ZERO, 0.55f); // dark right under it
		Drag(Step * 1.27f * Length, 10, 0.65f);
		break;
	}
	case model::DecorShadowKind::Stone:
	{
		const float Step{ std::max(2.0f, Shape.Reach * Width) };
		const float Reach{ Step * 2.7f * Length * Shape.Tall * UpBoost };
		Drag(Reach * 1.8f, 14, 0.35f, 1.1f); // a softer, longer shadow under it
		Copy(Ground2D, SoftAnchor(0.5f, 0.0f), cocos2d::Vec2(Dir.x, -Dir.y) * Step * 0.85f, 0.9f);
		Drag(Reach, 12, 0.85f); // the near shadow filled dark, like the contact occlusion
		break;
	}
	default:
		break;
	}
	if (Shape.Kind == model::DecorShadowKind::Stand || Shape.Kind == model::DecorShadowKind::Tuft)
	{
		// contact: a soft dark oval with an almost black core right at the lowest edge under the centre
		const float Opaque{ Shape.Width * Width };
		const cocos2d::Vec2 At((Shape.X - 0.5f) * Width, Shape.Foot * Height + Opaque * 0.05f); // a little above the lowest edge: right under the anchor, so the object sits in it
		for (const auto& [OvalWidth, OvalHeight, Opacity] : { std::tuple{ 1.19f, 0.42f, 1.0f }, std::tuple{ 0.7f, 0.24f, 1.0f } })
		{
			if (cocos2d::Sprite* const Oval = cocos2d::Sprite::createWithTexture(GetSoftEllipse()))
			{
				Oval->setColor(cocos2d::Color3B(InShadow.Color.r / 2, InShadow.Color.g / 2, InShadow.Color.b / 2)); // almost black
				Oval->setOpacity(static_cast<GLubyte>(std::clamp(255.0f * Opacity, 0.0f, 255.0f)));
				Oval->setScale(Opaque * OvalWidth / Oval->getContentSize().width, Opaque * OvalHeight / Oval->getContentSize().height); // the texture is 64 pixels, not 64 points
				Oval->setPosition(At);
				Ground2D->addChild(Oval);
			}
		}
	}
	{
		// the object sits a little in the ground, like in a shallow pit: the wall on the sun side is in shade, the far wall catches the light
		const bool bStone{ Shape.Kind == model::DecorShadowKind::Stone || Shape.Kind == model::DecorShadowKind::Lying }; // a lying thing is pressed in the same way
		const cocos2d::Color3B Dark(InShadow.Color.r / 2, InShadow.Color.g / 2, InShadow.Color.b / 2);
		const cocos2d::Color3B Lit(255, 246, 225);
		const cocos2d::Vec2 Along(Dir.x, -Dir.y);
		if (bStone)
		{
			// a stone's pit follows its own outline: its silhouette, a little bigger, peeks out dark on the sun side and lit on the far side
			const float Edge{ std::max(0.5f, 0.017f * Shape.Width * Width) }; // a thin rim: only a little sunk
			if (Shape.Flat >= 1.0f)
			{
				// a tall stone or a plank stack: the top of its picture is its top, not ground; only its base sinks, dark on the lower side
				Copy(Ground2D, SoftAnchor(0.5f, 0.0f), (Along + cocos2d::Vec2(0.0f, -1.0f)) * Edge, 0.8f, 1.02f, &Dark, -1);
			}
			else
			{
				Copy(Ground2D, SoftAnchor(0.5f, 0.0f), Along * Edge, 0.45f, 1.017f, &Lit, -2);
				Copy(Ground2D, SoftAnchor(0.5f, 0.0f), Along * -Edge, 0.8f, 1.02f, &Dark, -1);
			}
		}
		else
		{
			const float Opaque{ Shape.Width * Width };
			const cocos2d::Vec2 At((Shape.X - 0.5f) * Width, Shape.Foot * Height + Opaque * 0.05f);
			const float Turn{ -CC_RADIANS_TO_DEGREES(std::atan2(-Dir.y, Dir.x)) };
			cocos2d::Node* const Flat = cocos2d::Node::create();
			Flat->setPosition(At);
			Flat->setScaleY(0.35f);
			Ground2D->addChild(Flat, -1);
			// the dark crescent opens toward the shadow (a lit far wall looked like dirt around a bush, so the dark wall alone)
			for (const auto& [Color, Opacity, Rotation] : { std::tuple{ Dark, 150, Turn } })
			{
				if (cocos2d::Sprite* const Rim = cocos2d::Sprite::createWithTexture(GetPitRim()))
				{
					Rim->setColor(Color);
					Rim->setOpacity(static_cast<GLubyte>(Opacity));
					Rim->setScale(Opaque * 0.95f / Rim->getContentSize().width);
					Rim->setRotation(Rotation);
					Flat->addChild(Rim);
				}
			}
		}
	}
}
} // namespace game::view::cocos
