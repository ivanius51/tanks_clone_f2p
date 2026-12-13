#include "view/cocos/fx/Effects.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <vector>
#include <string>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "model/base/Log.h"
#include "model/base/Random.h"
#include "view/cocos/fx/BattleLightLayer.h"
#include "view/cocos/fx/ParticleLayer.h"
#include "view/cocos/fx/ShockwaveLayer.h"
#include "model/render/PointLights.h"
#include "services/ResourceManager.h"
#include "services/DepthLook.h"
#include "view/cocos/FrameLookup.h"
#include "view/cocos/fx/SpriteLight.h"
#include "ui/CocosConvert.h"
#include "ui/RenderOrder.h"

namespace game::view::cocos
{
namespace effects
{

	namespace
	{
		constexpr float EffectScale{ 2.0f };
		constexpr float DefaultFrameDelay{ 0.05f };
		constexpr int DefaultFrameCount{ 1 };
		constexpr std::string_view BigExplosionId{ "explosion_big" };
		constexpr std::string_view SmallExplosionId{ "explosion_small" };
		const char* const LightPoolFrame = "lamp_glow";

		/** The sprite animation of an effect, if it has one; some effects are particles alone. */
		void PlayFrames(const model::IConfigNode& Definition, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection,
			const EffectStyle& InStyle)
		{
			if (!Definition.Has("frames"))
			{
				return;
			}
			ResourceManager& Resources{ GameContext::Get<ResourceManager>() };
			const std::string FramePattern{ Definition.GetValueOr("frames", std::string()) };
			const int FrameCount{ Definition.GetValueOr("count", DefaultFrameCount) };
			auto CurrentAnimation{ cocos2d::Animation::create() };
			for (int Index = 1; Index <= FrameCount; ++Index)
			{
				cocos2d::SpriteFrame* const CurrentFrame = view::cocos::FindFrame(cocos2d::StringUtils::format(FramePattern.c_str(), Index));
				// A frame past the last one the art has: the effect ends there instead of flashing the missing-picture texture.
				if (!CurrentFrame || view::cocos::IsPlaceholder(CurrentFrame))
				{
					break;
				}
				CurrentAnimation->addSpriteFrame(CurrentFrame);
			}
			if (CurrentAnimation->getFrames().empty())
			{
				return;
			}
			CurrentAnimation->setDelayPerUnit(Definition.GetValueOr("delay", DefaultFrameDelay) / std::max(0.05f, InStyle.Speed));

			auto CurrentSprite{ cocos2d::Sprite::createWithSpriteFrame(CurrentAnimation->getFrames().front()->getSpriteFrame()) };
			CurrentSprite->setPosition(InPosition);
			const float Scale{ Definition.GetValueOr("scale", EffectScale) };
			CurrentSprite->setScale(Scale * InStyle.Width, Scale * InStyle.Length);
			CurrentSprite->setColor(view::cocos::ToCocos3B(InStyle.Tint));
			if (Definition.GetValueOr("face_shot", false) && !InShotDirection.isZero())
			{
				// The frame flies up; Cocos rotation is clockwise from up, so it turns to fly back against the shot.
				const cocos2d::Vec2 Back{ -InShotDirection };
				CurrentSprite->setRotation(CC_RADIANS_TO_DEGREES(std::atan2(Back.x, Back.y)));
				CurrentSprite->setAnchorPoint(cocos2d::Vec2(0.5f, 0.15f));
			}
			InParent.addChild(CurrentSprite, view::cocos::GetZOrder(model::RenderLayer::Effects));
			if (InStyle.Delay > 0.0f)
			{
				CurrentSprite->setVisible(false);
				CurrentSprite->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(InStyle.Delay), cocos2d::Show::create(), cocos2d::Animate::create(CurrentAnimation), cocos2d::RemoveSelf::create(), nullptr));
			}
			else
			{
				CurrentSprite->runAction(cocos2d::Sequence::create(cocos2d::Animate::create(CurrentAnimation), cocos2d::RemoveSelf::create(), nullptr));
			}
		}
		/** "drop": the spent shot sinks to the ground (shrinks along its flight) before the hit plays. */
		void PlayDrop(const model::IConfigNode& InNode, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection)
		{
			cocos2d::SpriteFrame* const Frame = view::cocos::FindFrame(InNode.GetValueOr("frame", std::string()));
			if (!Frame || view::cocos::IsPlaceholder(Frame))
			{
				return;
			}
			auto* const Shot = cocos2d::Sprite::createWithSpriteFrame(Frame);
			const float Scale{ InNode.GetValueOr("scale", 2.0f) };
			const float Seconds{ InNode.GetValueOr("seconds", 0.1f) };
			const float Slide{ InNode.GetValueOr("slide_tiles", 0.15f) * TileSize };
			Shot->setPosition(InPosition - InShotDirection * Slide);
			Shot->setScale(Scale);
			if (!InShotDirection.isZero())
			{
				Shot->setRotation(CC_RADIANS_TO_DEGREES(std::atan2(InShotDirection.x, InShotDirection.y)));
			}
			InParent.addChild(Shot, view::cocos::GetZOrder(model::RenderLayer::Bullets));
			Shot->runAction(cocos2d::Sequence::create(
				cocos2d::Spawn::create(cocos2d::MoveTo::create(Seconds, InPosition), cocos2d::ScaleTo::create(Seconds, Scale * InNode.GetValueOr("end_scale", 0.5f)), cocos2d::TintTo::create(Seconds, 90, 80, 70), nullptr),
				cocos2d::RemoveSelf::create(), nullptr));
		}

		constexpr int ScorchTextureSize{ 128 };
		constexpr int ScorchVariants{ 4 };
		constexpr float TwoPi{ 6.28318530718f };

		float SmoothStep(const float InFrom, const float InTo, const float InValue)
		{
			const float T{ std::clamp((InValue - InFrom) / (InTo - InFrom), 0.0f, 1.0f) };
			return T * T * (3.0f - 2.0f * T);
		}

		/** A scorch mark: a dark, irregular round blot, solid in the middle and fading out to nothing before its rim (no square edge). */
		cocos2d::Texture2D* MakeScorchTexture(const int InVariant)
		{
			const std::string Key{ "scorch_mark_" + std::to_string(InVariant) };
			cocos2d::TextureCache* const Cache = cocos2d::Director::getInstance()->getTextureCache();
			if (cocos2d::Texture2D* const Cached = Cache->getTextureForKey(Key))
			{
				return Cached;
			}
			const float PhaseA{ static_cast<float>(InVariant) * 1.7f + 0.3f };
			const float PhaseB{ static_cast<float>(InVariant) * 2.9f + 1.1f };
			const float PhaseC{ static_cast<float>(InVariant) * 4.3f + 2.2f };
			std::vector<unsigned char> Pixels(static_cast<size_t>(ScorchTextureSize) * ScorchTextureSize * 4, 0);
			for (int Y = 0; Y < ScorchTextureSize; ++Y)
			{
				for (int X = 0; X < ScorchTextureSize; ++X)
				{
					const float Dx{ (static_cast<float>(X) + 0.5f) / ScorchTextureSize * 2.0f - 1.0f };
					const float Dy{ (static_cast<float>(Y) + 0.5f) / ScorchTextureSize * 2.0f - 1.0f };
					const float Angle{ std::atan2(Dy, Dx) };
					// The rim wobbles with the angle so the blot is lumpy, never a circle.
					const float Rim{ 0.74f + 0.11f * std::sin(2.0f * Angle + PhaseA) + 0.08f * std::sin(3.0f * Angle + PhaseB) + 0.05f * std::sin(5.0f * Angle + PhaseC) };
					const float T{ std::sqrt(Dx * Dx + Dy * Dy) / Rim };
					const float Fall{ 1.0f - SmoothStep(0.0f, 1.0f, T) };
					const float Alpha{ Fall * Fall * 0.85f };
					unsigned char* const Pixel = &Pixels[(static_cast<size_t>(Y) * ScorchTextureSize + X) * 4];
					Pixel[0] = 18;
					Pixel[1] = 14;
					Pixel[2] = 11;
					Pixel[3] = static_cast<unsigned char>(Alpha * 255.0f);
				}
			}
			auto* const Image = new cocos2d::Image();
			Image->initWithRawData(Pixels.data(), static_cast<ssize_t>(Pixels.size()), ScorchTextureSize, ScorchTextureSize, 8);
			cocos2d::Texture2D* const Texture = Cache->addImage(Image, Key);
			Image->release();
			return Texture;
		}

		/** The shallow crater's rim: a soft dark ring, thickest on the sun side (top left), open at the far side. */
		cocos2d::Texture2D* MakeCraterRimTexture()
		{
			const std::string Key{ "crater_rim" };
			cocos2d::TextureCache* const Cache = cocos2d::Director::getInstance()->getTextureCache();
			if (cocos2d::Texture2D* const Cached = Cache->getTextureForKey(Key))
			{
				return Cached;
			}
			std::vector<unsigned char> Pixels(static_cast<size_t>(ScorchTextureSize) * ScorchTextureSize * 4, 0);
			constexpr float Soft{ 0.07f };
			for (int Y = 0; Y < ScorchTextureSize; ++Y)
			{
				for (int X = 0; X < ScorchTextureSize; ++X)
				{
					const float U{ (static_cast<float>(X) + 0.5f) / ScorchTextureSize - 0.5f };
					const float V{ (static_cast<float>(Y) + 0.5f) / ScorchTextureSize - 0.5f }; // down
					const float Outer{ 1.0f - SmoothStep(0.30f - Soft, 0.30f + Soft, std::sqrt(U * U + V * V)) };
					const float InnerU{ (U - 0.013f) / 0.273f };
					const float InnerV{ (V - 0.05f) / 0.27f };
					const float Inner{ 1.0f - SmoothStep(1.0f - Soft * 3.0f, 1.0f + Soft * 3.0f, std::sqrt(InnerU * InnerU + InnerV * InnerV)) };
					unsigned char* const Pixel = &Pixels[(static_cast<size_t>(Y) * ScorchTextureSize + X) * 4];
					Pixel[0] = 0;
					Pixel[1] = 0;
					Pixel[2] = 0;
					Pixel[3] = static_cast<unsigned char>(std::clamp(Outer * (1.0f - Inner) * 200.0f, 0.0f, 255.0f));
				}
			}
			auto* const Image = new cocos2d::Image();
			Image->initWithRawData(Pixels.data(), static_cast<ssize_t>(Pixels.size()), ScorchTextureSize, ScorchTextureSize, 8);
			cocos2d::Texture2D* const Texture = Cache->addImage(Image, Key);
			Image->release();
			return Texture;
		}

		// ---- scorch marks: a crater of the tileset's own ground patches with a few pieces lying in it ----
		constexpr int MaxScorchGroups{ 40 };
		const char* const ScorchGroupName = "scorch_group";

		struct ScorchStyle
		{
			cocos2d::Color3B Ground;
		};

		ScorchStyle GetScorchStyle(const std::string& InTileset)
		{
			if (InTileset == "snow")
			{
				return { cocos2d::Color3B(176, 190, 214) };
			}
			if (InTileset == "city")
			{
				return { cocos2d::Color3B(104, 104, 108) };
			}
			if (InTileset == "dirt")
			{
				return { cocos2d::Color3B(122, 100, 74) };
			}
			if (InTileset == "desert")
			{
				return { cocos2d::Color3B(176, 146, 104) };
			}
			return { cocos2d::Color3B(104, 116, 68) };
		}

		cocos2d::Color3B Mix(const cocos2d::Color3B& InColor, const cocos2d::Color3B& InToward, const float InShare, const float InDark)
		{
			const auto Channel = [InShare, InDark](const int InA, const int InB)
			{ return static_cast<GLubyte>(std::clamp((static_cast<float>(InA) * (1.0f - InShare) + static_cast<float>(InB) * InShare) * InDark, 0.0f, 255.0f)); };
			return cocos2d::Color3B(Channel(InColor.r, InToward.r), Channel(InColor.g, InToward.g), Channel(InColor.b, InToward.b));
		}

		/** The soft shadow ring of option 5: a blurred dark disc with a lower-right offset hole, so only the upper-left (sun side) rim stays dark. */
		cocos2d::Texture2D* MakeDipTexture()
		{
			const char* const Key = "crater_dip";
			if (cocos2d::Texture2D* const Cached = cocos2d::Director::getInstance()->getTextureCache()->getTextureForKey(Key))
			{
				return Cached;
			}
			constexpr int Size{ 300 }; // one pixel is 1/150 of a tile at the mockup scale (the texture is two tiles wide)
			std::vector<float> Alpha(Size * Size, 0.0f);
			const auto Inside = [](const int InX, const int InY, const float InCx, const float InCy, const float InRx, const float InRy)
			{
				const float Dx = (static_cast<float>(InX) + 0.5f - InCx) / InRx;
				const float Dy{ (static_cast<float>(InY) + 0.5f - InCy) / InRy };
				return Dx * Dx + Dy * Dy <= 1.0f;
			};
			for (int Y = 0; Y < Size; ++Y)
			{
				for (int X = 0; X < Size; ++X)
				{
					// a thin ring that is thicker on the upper-left: the hole sits a little lower and to the right
					Alpha[Y * Size + X] = Inside(X, Y, 150.0f, 150.0f, 90.0f, 90.0f) && !Inside(X, Y, 154.0f, 165.0f, 82.0f, 81.0f) ? 150.0f / 255.0f : 0.0f;
				}
			}
			// the mockup blurred it with a gaussian of about 9 px: three box passes of 17 px come close
			std::vector<float> Tmp(Alpha.size());
			constexpr int Half{ 8 };
			for (int Pass = 0; Pass < 6; ++Pass)
			{
				const bool bHorizontal{ Pass % 2 == 0 };
				for (int Y = 0; Y < Size; ++Y)
				{
					for (int X = 0; X < Size; ++X)
					{
						float Sum{ 0.0f };
						for (int K = -Half; K <= Half; ++K)
						{
							const int Sx{ bHorizontal ? std::clamp(X + K, 0, Size - 1) : X };
							const int Sy{ bHorizontal ? Y : std::clamp(Y + K, 0, Size - 1) };
							Sum += Alpha[Sy * Size + Sx];
						}
						Tmp[Y * Size + X] = Sum / static_cast<float>(2 * Half + 1);
					}
				}
				Alpha.swap(Tmp);
			}
			std::vector<unsigned char> Pixels(Size * Size * 4, 0);
			for (int I = 0; I < Size * Size; ++I)
			{
				Pixels[I * 4 + 3] = static_cast<unsigned char>(std::clamp(Alpha[I], 0.0f, 1.0f) * 255.0f);
			}
			auto* const Img = new cocos2d::Image();
			Img->initWithRawData(Pixels.data(), Pixels.size(), Size, Size, 8);
			cocos2d::Texture2D* const Texture = cocos2d::Director::getInstance()->getTextureCache()->addImage(Img, Key);
			Img->release();
			return Texture;
		}

		/** The average colour of a tileset's decor patch (they differ: brown on field and snow, green on dirt), to tint it to a given colour by multiplying. */
		cocos2d::Color3B GetPatchAverage(const std::string& InTileset, const int InIndex)
		{
			static const std::map<std::string, std::array<cocos2d::Color3B, 3>> Averages = {
				{ "field", { cocos2d::Color3B(90, 64, 46), cocos2d::Color3B(70, 51, 36), cocos2d::Color3B(117, 112, 101) } },
				{ "snow", { cocos2d::Color3B(72, 53, 37), cocos2d::Color3B(53, 38, 27), cocos2d::Color3B(116, 120, 113) } },
				{ "dirt", { cocos2d::Color3B(99, 125, 55), cocos2d::Color3B(89, 112, 47), cocos2d::Color3B(103, 86, 66) } },
				{ "desert", { cocos2d::Color3B(104, 56, 33), cocos2d::Color3B(95, 50, 29), cocos2d::Color3B(144, 112, 82) } },
			};
			const auto Found{ Averages.find(InTileset) };
			return Found == Averages.end() ? cocos2d::Color3B(90, 64, 46) : Found->second[static_cast<size_t>(std::clamp(InIndex, 0, 2))];
		}

		/** A tileset patch (its soft blotchy shape) coloured so that it ends up close to InColor. */
		cocos2d::Sprite* MakeScorchPatch(const std::string& InTileset, const int InIndex, const cocos2d::Color3B& InColor)
		{
			cocos2d::SpriteFrame* const Frame = cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(InTileset + "/decor_patch0" + std::to_string(InIndex)); // not FindFrame: a missing patch just means no tint patch
			if (!Frame)
			{
				return nullptr;
			}
			auto* const Patch = cocos2d::Sprite::createWithSpriteFrame(Frame);
			const cocos2d::Color3B Average{ GetPatchAverage(InTileset, InIndex) };
			const auto Channel = [](const int InWanted, const int InHave)
			{ return static_cast<GLubyte>(std::clamp(InWanted * 255 / std::max(InHave, 1), 0, 255)); };
			Patch->setColor(cocos2d::Color3B(Channel(InColor.r, Average.r), Channel(InColor.g, Average.g), Channel(InColor.b, Average.b)));
			return Patch;
		}

		/** "scorch": the crater (the tileset's patches, darkened, with a soft bowl) and, with "pieces", a few bits of debris lying in it. */
		void PlayScorch(const model::IConfigNode& InNode, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const float InDelay)
		{
			DepthLook& Depth{ GameContext::Get<DepthLook>() };
			std::string Tileset{ Depth.GetLevelTileset() };
			ScorchStyle Style{ GetScorchStyle(Tileset) };
			const float Diameter{ InNode.GetValueOr("diameter_tiles", 1.35f) * TileSize * 1.4f };
			// the oldest marks go first when there are too many
			int Count{ 0 };
			for (cocos2d::Node* const Child : InParent.getChildren())
			{
				Count += Child->getName() == ScorchGroupName ? 1 : 0;
			}
			for (cocos2d::Node* const Child : InParent.getChildren())
			{
				if (Count <= MaxScorchGroups)
				{
					break;
				}
				if (Child->getName() == ScorchGroupName && Child->getTag() == 0)
				{
					Child->setTag(1);
					Child->stopAllActions();
					Child->runAction(cocos2d::Sequence::create(cocos2d::FadeOut::create(2.0f), cocos2d::RemoveSelf::create(), nullptr));
					--Count;
				}
			}
			auto* const Group = cocos2d::Node::create();
			Group->setName(ScorchGroupName);
			Group->setPosition(InPosition);
			Group->setCascadeOpacityEnabled(true);
			Group->setOpacity(0);
			InParent.addChild(Group, view::cocos::GetZOrder(model::RenderLayer::Debris));
			// option 5, the shallow crater: a big darkened tileset patch, a soft shadow ring darkest on the sun side, a smaller lighter patch in the bowl
			const GLubyte Strength{ static_cast<GLubyte>(InNode.GetValueOr("opacity", 190)) };
			const bool bSnow{ Tileset == "snow" };
			const float Unit{ Diameter / (1.35f * TileSize) };
			const std::string PatchBase{ Tileset.empty() ? "field" : Tileset };
			const float Gain{ static_cast<float>(Strength) / 190.0f };
			const auto Place = [&](cocos2d::Sprite* const InSprite, const float InTiles, const float InOpacity, const cocos2d::Vec2& InShift, const int InZ)
			{
				if (!InSprite)
				{
					return;
				}
				InSprite->setScale(InTiles * Unit * TileSize / InSprite->getContentSize().width);
				InSprite->setRotation(cocos2d::RandomHelper::random_real(0.0f, 360.0f));
				InSprite->setPosition(InShift * Unit * TileSize);
				InSprite->setOpacity(static_cast<GLubyte>(std::min(255.0f, InOpacity * Gain * 255.0f)));
				Group->addChild(InSprite, InZ);
			};
			const cocos2d::Color3B Dark{ bSnow ? cocos2d::Color3B(61, 63, 72) : Mix(cocos2d::Color3B(47, 33, 21), Style.Ground, 0.2f, 1.0f) };
			const cocos2d::Color3B Light{ bSnow ? cocos2d::Color3B(85, 89, 98) : Mix(cocos2d::Color3B(63, 48, 32), Style.Ground, 0.2f, 1.0f) };
			Place(MakeScorchPatch(PatchBase, 0, Dark), 1.9f, 0.6f, {}, 1);
			auto* const Dip = cocos2d::Sprite::createWithTexture(MakeDipTexture());
			Dip->setBlendFunc(cocos2d::BlendFunc::ALPHA_NON_PREMULTIPLIED);
			Dip->setColor(cocos2d::Color3B::BLACK);
			Place(Dip, 2.0f, 1.0f, {}, 2);
			Dip->setRotation(cocos2d::RandomHelper::random_real(-25.0f, 25.0f));
			Place(MakeScorchPatch(PatchBase, 1, Light), 1.1f, 0.55f, { 0.04f, -0.05f }, 3);
			const float Hold{ InNode.GetValueOr("seconds", 25.0f) };
			const float Fade{ cocos2d::RandomHelper::random_real(InNode.GetValueOr("fade_min", 30.0f), InNode.GetValueOr("fade_max", 70.0f)) };
			Group->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(InDelay), cocos2d::FadeIn::create(0.05f),
				cocos2d::DelayTime::create(Hold), cocos2d::FadeOut::create(Fade), cocos2d::RemoveSelf::create(), nullptr));
		}

		/** "decal": a mark left on the ground (random turn), fading out over its seconds. */
		void PlayDecal(const model::IConfigNode& InNode, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const float InDelay)
		{
			// "scorch" is drawn here: one soft round blot per mark, "diameter_tiles" across.
			const std::string FrameName{ InNode.GetValueOr("frame", std::string()) };
			cocos2d::Sprite* Mark{ nullptr };
			if (FrameName == "scorch")
			{
				PlayScorch(InNode, InParent, InPosition, InDelay);
				return;
			}
			else
			{
				cocos2d::SpriteFrame* const Frame = view::cocos::FindFrame(FrameName);
				if (!Frame || view::cocos::IsPlaceholder(Frame))
				{
					return;
				}
				Mark = cocos2d::Sprite::createWithSpriteFrame(Frame);
				Mark->setScale(InNode.GetValueOr("scale", 1.0f));
			}
			Mark->setPosition(InPosition);
			Mark->setRotation(cocos2d::RandomHelper::random_real(0.0f, 360.0f));
			const int Opacity{ InNode.GetValueOr("opacity", 200) };
			Mark->setOpacity(0);
			InParent.addChild(Mark, view::cocos::GetZOrder(model::RenderLayer::Debris));
			Mark->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(InDelay), cocos2d::FadeTo::create(0.05f, static_cast<GLubyte>(Opacity)),
				cocos2d::DelayTime::create(InNode.GetValueOr("seconds", 8.0f)), cocos2d::FadeOut::create(1.0f), cocos2d::RemoveSelf::create(), nullptr));
		}
	}

	void Play(const std::string_view InEffectId, cocos2d::Node* const InParent, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection, const EffectStyle& InStyle)
	{
		if (!InParent || InEffectId.empty())
		{
			return;
		}
		ResourceManager& Resources{ GameContext::Get<ResourceManager>() };
		const FPersistentString Path{ Resources.ResolvePath(ids::configs::Effects, model::ResourceKind::Config) };
		const model::IConfigNode* const Definition = GameContext::Get<ConfigReader>().GetConfig(Path).FindChild(InEffectId);
		if (!Definition)
		{
			model::Log::Error("effects: no effect %s in %s", std::string(InEffectId).c_str(), std::string(Path.View()).c_str());
			return;
		}

		PlayDefinition(*Definition, *InParent, InPosition, InShotDirection, InStyle);
	}

	void PlayDefinition(const model::IConfigNode& InDefinition, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection, const EffectStyle& InStyle)
	{
		float DropSeconds{ 0.0f };
		if (const model::IConfigNode* const DropNode = InDefinition.FindChild("drop"))
		{
			PlayDrop(*DropNode, InParent, InPosition, InShotDirection);
			DropSeconds = DropNode->GetValueOr("seconds", 0.1f);
		}
		if (const model::IConfigNode* const DecalNode = InDefinition.FindChild("decal"))
		{
			PlayDecal(*DecalNode, InParent, InPosition, DropSeconds);
		}
		EffectStyle Style{ InStyle };
		Style.Delay += DropSeconds;
		PlayFrames(InDefinition, InParent, InPosition, InShotDirection, Style);
		if (const model::IConfigNode* const ParticlesNode = InDefinition.FindChild("particles"))
		{
			ParticleLayer* const Particles = ParticleLayer::GetCurrent();
			if (Particles && Particles->getParent() == &InParent)
			{
				Particles->Burst(*ParticlesNode, InPosition, InShotDirection);
			}
		}
		if (const model::IConfigNode* const WaveNode = InDefinition.FindChild("shockwave"))
		{
			ShockwaveLayer* const Waves = ShockwaveLayer::GetCurrent();
			if (Waves && Waves->getParent() == &InParent)
			{
				Waves->Spawn(model::ShockwaveDef::FromNode(*WaveNode), InPosition);
			}
		}
		if (const model::IConfigNode* const LightNode = InDefinition.FindChild("light"))
		{
			model::PointLightDef Light{ model::PointLightDef::FromNode(*LightNode) };
			Light.RadiusTiles *= InStyle.LightRadius;
			Light.Intensity *= InStyle.LightIntensity;
			if (InStyle.bLightColor)
			{
				Light.Tint = InStyle.LightColor;
			}
			AddFlash(Light, InParent, InPosition);
		}
	}

	void AddFlash(const model::PointLightDef& InDef, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition)
	{
		SpriteLight& Light{ GameContext::Get<SpriteLight>() };
		if (!InDef.IsValid() || !Light.IsEnabled())
		{
			return;
		}
		const float Radius{ InDef.RadiusTiles * TileSize };
		const cocos2d::Vec2 Center{ InParent.convertToWorldSpace(InPosition) };
		const cocos2d::Vec2 Edge{ InParent.convertToWorldSpace(InPosition + cocos2d::Vec2(Radius, 0.0f)) };
		Light.AddFlash(InDef, { Center.x, Center.y }, Center.distance(Edge));
		if (!BattleLightLayer::DrawsFlashes())
		{
			AddLightPool(InDef, InParent, InPosition, Radius);
		}
	}

	void AddLightPool(const model::PointLightDef& InDef, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const float InRadius)
	{
		cocos2d::SpriteFrame* const Frame = view::cocos::FindFrame(LightPoolFrame);
		if (!Frame || Frame->getOriginalSize().width <= 0.0f)
		{
			return;
		}
		auto* const Pool = cocos2d::Sprite::createWithSpriteFrame(Frame);
		Pool->setPosition(InPosition);
		Pool->setScale(InRadius * 2.0f / Frame->getOriginalSize().width);
		// Source times destination plus destination: the pool brightens what is under it by its own color instead of painting over it.
		Pool->setBlendFunc({ GL_DST_COLOR, GL_ONE });
		const auto Channel = [&InDef](const std::uint8_t InValue)
		{
			return static_cast<GLubyte>(std::min(255.0f, InValue * InDef.Intensity));
		};
		Pool->setColor(cocos2d::Color3B(Channel(InDef.Tint.R), Channel(InDef.Tint.G), Channel(InDef.Tint.B)));
		InParent.addChild(Pool, view::cocos::GetZOrder(model::RenderLayer::Debris));
		Pool->runAction(cocos2d::Sequence::create(cocos2d::TintTo::create(InDef.Life, cocos2d::Color3B::BLACK), cocos2d::RemoveSelf::create(), nullptr));
	}

	namespace
	{
		const char* const CharKey = "wreck_char";
		const char* const CharFragment = R"GLSL(
#ifdef GL_ES
precision mediump float;
#endif
varying vec4 v_fragmentColor;
varying vec2 v_texCoord;
uniform vec4 u_rect;     // the part's rectangle in the texture
uniform vec3 u_ground;   // the ground colour it is pulled toward
uniform float u_feather; // 1 softens the cut edges
float hash(vec2 p)
{
	return fract(sin(dot(p + u_ground.xy, vec2(127.1, 311.7))) * 43758.5453);
}
float noise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
void main()
{
	vec4 c = texture2D(CC_Texture0, v_texCoord);
	vec2 l = (v_texCoord - u_rect.xy) / u_rect.zw;
	float edge = min(min(l.x, 1.0 - l.x), min(l.y, 1.0 - l.y));
	float e = edge + (noise(l * 6.0) - 0.5) * 0.7;        // a ragged, torn outline
		float sunk = smoothstep(0.0, 0.45, l.y);                // the lower edge fades into the bowl
	float a = smoothstep(0.75, 0.95, c.a) * mix(1.0, smoothstep(0.1, 0.24, e) * sunk, u_feather) * v_fragmentColor.a;
	vec3 rgb = c.rgb / max(c.a, 0.01);
	float g = dot(rgb, vec3(0.3, 0.59, 0.11));
	vec3 col = mix(rgb, vec3(g), 0.7);   // desaturated
	col = mix(col, u_ground, 0.3);       // toward the ground
	col = mix(col, vec3(0.04), 0.5) * 0.5; // burnt, flat dark
	gl_FragColor = vec4(col * a, a);
}
)GLSL";

		/** The part drawn charred and with soft edges: desaturated, blended toward the ground, at about 40% brightness. */
		void CharPart(cocos2d::Sprite& InPart, const cocos2d::Color3B& InGround)
		{
			cocos2d::GLProgram* Program{ cocos2d::GLProgramCache::getInstance()->getGLProgram(CharKey) };
			if (!Program)
			{
				Program = cocos2d::GLProgram::createWithByteArrays(cocos2d::ccPositionTextureColor_vert, CharFragment);
				if (!Program)
				{
					return;
				}
				cocos2d::GLProgramCache::getInstance()->addGLProgram(Program, CharKey);
			}
			cocos2d::Texture2D* const Texture = InPart.getTexture();
			if (!Texture)
			{
				return;
			}
			const cocos2d::SpriteFrame* const Frame = InPart.getSpriteFrame();
			if (!Frame)
			{
				return;
			}
			cocos2d::Rect Rect{ Frame->getRectInPixels() };
			if (Frame->isRotated())
			{
				std::swap(Rect.size.width, Rect.size.height);
			}
			const float Wide{ static_cast<float>(Texture->getPixelsWide()) };
			const float High{ static_cast<float>(Texture->getPixelsHigh()) };
			const float Scale{ 1.0f };
			const bool bPlain{ true };
			auto* const State = cocos2d::GLProgramState::create(Program);
			State->setUniformVec4("u_rect", cocos2d::Vec4(Rect.origin.x * Scale / Wide, Rect.origin.y * Scale / High, Rect.size.width * Scale / Wide, Rect.size.height * Scale / High));
			State->setUniformVec3("u_ground", cocos2d::Vec3(InGround.r / 255.0f, InGround.g / 255.0f, InGround.b / 255.0f));
			State->setUniformFloat("u_feather", bPlain ? 1.0f : 0.0f);
			InPart.setBlendFunc(cocos2d::BlendFunc::ALPHA_PREMULTIPLIED);
			InPart.setGLProgramState(State);
		}
	}

	void ThrowHullPieces(cocos2d::Sprite& InSource, const HullPieces& InPieces)
	{
		cocos2d::SpriteFrame* const Frame = InSource.getSpriteFrame();
		cocos2d::Node* const Layer = InSource.getParent();
		if (!Frame || !Layer || InPieces.Count <= 0)
		{
			return;
		}
		const cocos2d::Rect Whole{ Frame->getRect() };
		const cocos2d::Size Content{ InSource.getContentSize() };
		const int Grid{ std::max(1, InPieces.Grid) };
		// an odd grid skips its middle cell: that is the turret dome, thrown on its own
		std::vector<int> Cells;
		for (int Index = 0; Index < Grid * Grid; ++Index)
		{
			if (Grid % 2 == 0 || Index != Grid * Grid / 2)
			{
				Cells.push_back(Index);
			}
		}
		for (int Index = static_cast<int>(Cells.size()) - 1; Index > 0; --Index)
		{
			std::swap(Cells[Index], Cells[model::VisualRandom().Int(0, Index)]);
		}
		const cocos2d::Vec2 Center{ InSource.getPosition() };
		for (int Index = 0; Index < std::min(InPieces.Count, static_cast<int>(Cells.size())); ++Index)
		{
			const int Column{ Cells[Index] % Grid };
			const int Row{ Cells[Index] / Grid };
			const float CellWide{ Whole.size.width / Grid };
			const float CellHigh{ Whole.size.height / Grid };
			// a frame stored rotated in the atlas has its x axis along the atlas y and its y axis (up) along the atlas x
			const float FromBottom{ Whole.size.height - (Row + 1) * CellHigh };
			const cocos2d::Rect Part{ Frame->isRotated() ? cocos2d::Rect(Whole.origin.x + FromBottom, Whole.origin.y + Column * CellWide, CellWide, CellHigh)
														 : cocos2d::Rect(Whole.origin.x + Column * CellWide, Whole.origin.y + Row * CellHigh, CellWide, CellHigh) };
			cocos2d::SpriteFrame* const PieceFrame = cocos2d::SpriteFrame::createWithTexture(Frame->getTexture(), Part, Frame->isRotated(), cocos2d::Vec2::ZERO, Part.size);
			cocos2d::Sprite* const Piece = cocos2d::Sprite::createWithSpriteFrame(PieceFrame);
			const cocos2d::Vec2 Local((Column + 0.5f) * Content.width / Grid, (Grid - Row - 0.5f) * Content.height / Grid);
			const cocos2d::Vec2 Position{ Layer->convertToNodeSpace(InSource.convertToWorldSpace(Local)) };
			Piece->setPosition(Position);
			Piece->setRotation(InSource.getRotation());
			Piece->setScale(InSource.getScaleX());
			Piece->setColor(InPieces.Tint);
			Layer->addChild(Piece, view::cocos::GetZOrder(model::RenderLayer::Effects));
			cocos2d::Vec2 Outward{ Position - Center };
			Outward = Outward.isZero() ? cocos2d::Vec2(0.0f, 1.0f) : Outward.getNormalized();
			Outward.rotate(cocos2d::Vec2::ZERO, model::VisualRandom().Float(-0.5f, 0.5f));
			const float Distance{ InPieces.Distance * model::VisualRandom().Float(0.6f, 1.0f) };
			const float Seconds{ InPieces.Seconds };
			const float Hold{ InPieces.HoldSeconds };
			const float Brightness{ InPieces.Brightness };
			Piece->runAction(cocos2d::Sequence::create(
				cocos2d::Spawn::create(
					cocos2d::EaseOut::create(cocos2d::MoveBy::create(Seconds, Outward * Distance), 2.0f),
					cocos2d::RotateBy::create(Seconds, model::VisualRandom().Float(-270.0f, 270.0f)),
					cocos2d::ScaleBy::create(Seconds, 0.85f),
					nullptr),
				cocos2d::CallFunc::create([Piece, Hold, Brightness]()
					{ SettleWreckPart(*Piece, Hold, true, Brightness); }),
				nullptr));
		}
	}

	void SettleWreckPart(cocos2d::Sprite& InPart, const float InHoldSeconds, const bool bInPiece, const float InBrightness)
	{
		const std::string Tileset{ GameContext::Get<DepthLook>().GetLevelTileset() };
		const cocos2d::Color3B Ground{ GetScorchStyle(Tileset).Ground };
		const float Width{ InPart.getContentSize().width * std::abs(InPart.getScaleX()) };
		// charred: a strong dark multiply with the colour pulled toward the ground, so it reads as a dark part lying in the hole
		InPart.setColor(cocos2d::Color3B::WHITE);
		if (bInPiece)
		{
			// a cut piece of the hull: a flat charred brick (the soft-edged charring shader loses these tiny cells)
			const float Shade{ cocos2d::RandomHelper::random_real(0.8f, 1.15f) };
			const float Gain{ Shade * InBrightness };
			InPart.setColor(cocos2d::Color3B(static_cast<GLubyte>(72 * Gain), static_cast<GLubyte>(62 * Gain), static_cast<GLubyte>(54 * Gain)));
		}
		else
		{
			CharPart(InPart, Ground);
		}
		InPart.setOpacity(235);
		InPart.setCascadeOpacityEnabled(true);
		InPart.setLocalZOrder(view::cocos::GetZOrder(model::RenderLayer::Debris));
		(void)Width;
		const float Fade{ cocos2d::RandomHelper::random_real(30.0f, 70.0f) };
		InPart.runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(InHoldSeconds), cocos2d::FadeOut::create(Fade), cocos2d::RemoveSelf::create(), nullptr));
	}

	void Explosion(cocos2d::Node* const InParent, const cocos2d::Vec2& InPosition, const bool bInBig)
	{
		Play(bInBig ? BigExplosionId : SmallExplosionId, InParent, InPosition);
	}

	void RepairPulse(cocos2d::Node* const InParent, const cocos2d::Vec2& InPosition)
	{
		if (!InParent)
		{
			return;
		}
		auto Ring{ cocos2d::DrawNode::create() };
		Ring->drawCircle(cocos2d::Vec2::ZERO, TileSize * 0.6f, 0.0f, 32, false, cocos2d::Color4F(0.4f, 1.0f, 0.5f, 1.0f));
		Ring->drawSolidCircle(cocos2d::Vec2::ZERO, TileSize * 0.6f, 0.0f, 32, cocos2d::Color4F(0.4f, 1.0f, 0.5f, 0.25f));
		Ring->setPosition(InPosition);
		Ring->setScale(0.5f);
		InParent->addChild(Ring, view::cocos::GetZOrder(model::RenderLayer::Effects));
		Ring->runAction(cocos2d::Sequence::create(
			cocos2d::Spawn::create(cocos2d::ScaleTo::create(0.4f, 1.3f), cocos2d::FadeOut::create(0.4f), nullptr),
			cocos2d::RemoveSelf::create(),
			nullptr));
	}

	void SpawnFlash(cocos2d::Node* const InParent, const cocos2d::Vec2& InPosition)
	{
		if (!InParent)
		{
			return;
		}

		cocos2d::SpriteFrame* const CurrentFrame = view::cocos::FindFrame("spawn_marker");
		if (!CurrentFrame)
		{
			return;
		}

		auto CurrentSprite{ cocos2d::Sprite::createWithSpriteFrame(CurrentFrame) };
		CurrentSprite->setPosition(InPosition);
		CurrentSprite->setScale(EffectScale);
		CurrentSprite->setOpacity(0);
		InParent->addChild(CurrentSprite, view::cocos::GetZOrder(model::RenderLayer::Effects));
		CurrentSprite->runAction(cocos2d::RotateBy::create(0.5f, 90.0f));
		CurrentSprite->runAction(cocos2d::Sequence::create(
			cocos2d::FadeTo::create(0.25f, 230),
			cocos2d::Spawn::create(cocos2d::FadeOut::create(0.25f), cocos2d::ScaleTo::create(0.25f, EffectScale * 0.4f), nullptr),
			cocos2d::RemoveSelf::create(),
			nullptr));
	}

} // namespace effects
} // namespace game::view::cocos
