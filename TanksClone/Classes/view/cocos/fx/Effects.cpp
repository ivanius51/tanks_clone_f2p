#include "view/cocos/fx/Effects.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include <string>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "model/base/Log.h"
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
		constexpr float EffectScale = 2.0f;
		constexpr float DefaultFrameDelay = 0.05f;
		constexpr int DefaultFrameCount = 1;
		constexpr std::string_view BigExplosionId = "explosion_big";
		constexpr std::string_view SmallExplosionId = "explosion_small";
		const char* const LightPoolFrame = "lamp_glow";

		/** The sprite animation of an effect, if it has one; some effects are particles alone. */
		void PlayFrames(const model::IConfigNode& Definition, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection,
			const EffectStyle& InStyle)
		{
			if (!Definition.Has("frames"))
			{
				return;
			}
			ResourceManager& Resources = GameContext::Get<ResourceManager>();
			const std::string FramePattern = Definition.GetValueOr("frames", std::string());
			const int FrameCount = Definition.GetValueOr("count", DefaultFrameCount);
			auto CurrentAnimation = cocos2d::Animation::create();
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

			auto CurrentSprite = cocos2d::Sprite::createWithSpriteFrame(CurrentAnimation->getFrames().front()->getSpriteFrame());
			CurrentSprite->setPosition(InPosition);
			const float Scale = Definition.GetValueOr("scale", EffectScale);
			CurrentSprite->setScale(Scale * InStyle.Width, Scale * InStyle.Length);
			CurrentSprite->setColor(view::cocos::ToCocos3B(InStyle.Tint));
			if (Definition.GetValueOr("face_shot", false) && !InShotDirection.isZero())
			{
				// The frame flies up; Cocos rotation is clockwise from up, so it turns to fly back against the shot.
				const cocos2d::Vec2 Back = -InShotDirection;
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
			const float Scale = InNode.GetValueOr("scale", 2.0f);
			const float Seconds = InNode.GetValueOr("seconds", 0.1f);
			const float Slide = InNode.GetValueOr("slide_tiles", 0.15f) * TileSize;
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

		constexpr int ScorchTextureSize = 128;
		constexpr int ScorchVariants = 4;
		constexpr float TwoPi = 6.28318530718f;

		float SmoothStep(const float InFrom, const float InTo, const float InValue)
		{
			const float T = std::clamp((InValue - InFrom) / (InTo - InFrom), 0.0f, 1.0f);
			return T * T * (3.0f - 2.0f * T);
		}

		/** A scorch mark: a dark, irregular round blot, solid in the middle and fading out to nothing before its rim (no square edge). */
		cocos2d::Texture2D* MakeScorchTexture(const int InVariant)
		{
			const std::string Key = "scorch_mark_" + std::to_string(InVariant);
			cocos2d::TextureCache* const Cache = cocos2d::Director::getInstance()->getTextureCache();
			if (cocos2d::Texture2D* const Cached = Cache->getTextureForKey(Key))
			{
				return Cached;
			}
			const float PhaseA = static_cast<float>(InVariant) * 1.7f + 0.3f;
			const float PhaseB = static_cast<float>(InVariant) * 2.9f + 1.1f;
			const float PhaseC = static_cast<float>(InVariant) * 4.3f + 2.2f;
			std::vector<unsigned char> Pixels(static_cast<size_t>(ScorchTextureSize) * ScorchTextureSize * 4, 0);
			for (int Y = 0; Y < ScorchTextureSize; ++Y)
			{
				for (int X = 0; X < ScorchTextureSize; ++X)
				{
					const float Dx = (static_cast<float>(X) + 0.5f) / ScorchTextureSize * 2.0f - 1.0f;
					const float Dy = (static_cast<float>(Y) + 0.5f) / ScorchTextureSize * 2.0f - 1.0f;
					const float Angle = std::atan2(Dy, Dx);
					// The rim wobbles with the angle so the blot is lumpy, never a circle.
					const float Rim = 0.74f + 0.11f * std::sin(2.0f * Angle + PhaseA) + 0.08f * std::sin(3.0f * Angle + PhaseB) + 0.05f * std::sin(5.0f * Angle + PhaseC);
					const float T = std::sqrt(Dx * Dx + Dy * Dy) / Rim;
					const float Fall = 1.0f - SmoothStep(0.0f, 1.0f, T);
					const float Alpha = Fall * Fall * 0.85f;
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
			const std::string Key = "crater_rim";
			cocos2d::TextureCache* const Cache = cocos2d::Director::getInstance()->getTextureCache();
			if (cocos2d::Texture2D* const Cached = Cache->getTextureForKey(Key))
			{
				return Cached;
			}
			std::vector<unsigned char> Pixels(static_cast<size_t>(ScorchTextureSize) * ScorchTextureSize * 4, 0);
			constexpr float Soft = 0.07f;
			for (int Y = 0; Y < ScorchTextureSize; ++Y)
			{
				for (int X = 0; X < ScorchTextureSize; ++X)
				{
					const float U = (static_cast<float>(X) + 0.5f) / ScorchTextureSize - 0.5f;
					const float V = (static_cast<float>(Y) + 0.5f) / ScorchTextureSize - 0.5f; // down
					const float Outer = 1.0f - SmoothStep(0.30f - Soft, 0.30f + Soft, std::sqrt(U * U + V * V));
					const float InnerU = (U - 0.013f) / 0.273f;
					const float InnerV = (V - 0.05f) / 0.27f;
					const float Inner = 1.0f - SmoothStep(1.0f - Soft * 3.0f, 1.0f + Soft * 3.0f, std::sqrt(InnerU * InnerU + InnerV * InnerV));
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
		constexpr int MaxScorchGroups = 40;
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

		/**
		 * The whole shallow crater in one texture (option 5): a smooth lighter bowl in the ground's colour and one soft dark rim,
		 * darkest on the sun side, with a soft round edge. No rings, no dark centre.
		 */
		cocos2d::Texture2D* MakeCraterTexture(const std::string& InKey, const int InVariant, const cocos2d::Color3B& InBowl, const cocos2d::Color3B& InRim, const float InBowlAlpha)
		{
			const std::string Key = "crater_tex_" + InKey + std::to_string(InVariant);
			if (cocos2d::Texture2D* const Cached = cocos2d::Director::getInstance()->getTextureCache()->getTextureForKey(Key))
			{
				return Cached;
			}
			constexpr int Size = 256;
			std::vector<unsigned char> Pixels(Size * Size * 4);
			for (int Y = 0; Y < Size; ++Y)
			{
				for (int X = 0; X < Size; ++X)
				{
					const float Dx = (static_cast<float>(X) + 0.5f) / Size * 2.0f - 1.0f;
					const float Dy = (static_cast<float>(Y) + 0.5f) / Size * 2.0f - 1.0f;
					// low-frequency noise bends the outline (about +-25%); a second one makes the rim uneven and broken in places
					const auto Noise = [InVariant](const float InX, const float InY, const float InSeed)
					{
						const auto Hash = [InVariant, InSeed](const int InI, const int InJ)
						{ return std::fmod(std::sin(static_cast<float>(InI) * 127.1f + static_cast<float>(InJ) * 311.7f + InSeed + static_cast<float>(InVariant) * 17.3f) * 43758.5453f, 1.0f) * 0.5f + 0.5f; };
						const int I = static_cast<int>(std::floor(InX));
						const int J = static_cast<int>(std::floor(InY));
						const float Fx = SmoothStep(0.0f, 1.0f, InX - static_cast<float>(I));
						const float Fy = SmoothStep(0.0f, 1.0f, InY - static_cast<float>(J));
						const float Top = Hash(I, J) * (1.0f - Fx) + Hash(I + 1, J) * Fx;
						const float Bottom = Hash(I, J + 1) * (1.0f - Fx) + Hash(I + 1, J + 1) * Fx;
						return Top * (1.0f - Fy) + Bottom * Fy;
					};
					const float Stretch = 1.0f + 0.18f * (static_cast<float>(InVariant % 3) - 1.0f);
					const float R = std::sqrt(Dx * Dx * Stretch + Dy * Dy / Stretch) / (0.78f + 0.5f * Noise(Dx * 1.7f + 4.0f, Dy * 1.7f + 4.0f, 1.0f));
					const float RimBreak = 0.35f + 0.65f * Noise(Dx * 3.2f + 9.0f, Dy * 3.2f + 9.0f, 7.0f);
					const float Sun = 0.5f + 0.5f * (-Dx * 0.6f + Dy * 0.8f) / std::max(R, 0.001f); // darkest at the upper left
					const float Edge = (1.0f - SmoothStep(0.88f, 1.0f, R)) * (1.0f - SmoothStep(0.8f, 1.0f, std::sqrt(Dx * Dx + Dy * Dy)));
					const float BowlA = InBowlAlpha * (1.0f - SmoothStep(0.55f, 0.9f, R) * 0.35f) * Edge;
					const float RimShape = std::exp(-std::pow((R - 0.82f) / 0.14f, 2.0f));
					const float RimA = RimShape * (0.35f + 0.5f * Sun) * RimBreak * 1.25f * Edge;
					// the inner wall: the sun-side wall lies in shadow (dark), the far wall catches light, the floor is level - it reads as a hole
					const float Wall = SmoothStep(0.3f, 0.85f, R) * (1.0f - SmoothStep(0.85f, 1.0f, R));
					const float Shade = 1.0f - Wall * (Sun * 0.9f - 0.35f);
					const float A = std::max(BowlA * (1.0f + Wall * Sun * 0.5f), RimA);
					const float T = RimA / std::max(A, 0.001f);
					const unsigned char Alpha = static_cast<unsigned char>(std::clamp(A, 0.0f, 1.0f) * 255.0f);
					unsigned char* const Out = &Pixels[(Y * Size + X) * 4];
					const float Lit = std::clamp(Shade, 0.0f, 1.3f);
					Out[0] = static_cast<unsigned char>(std::min(255.0f, (InBowl.r * (1.0f - T) + InRim.r * T) * (T > 0.5f ? 1.0f : Lit)));
					Out[1] = static_cast<unsigned char>(std::min(255.0f, (InBowl.g * (1.0f - T) + InRim.g * T) * (T > 0.5f ? 1.0f : Lit)));
					Out[2] = static_cast<unsigned char>(std::min(255.0f, (InBowl.b * (1.0f - T) + InRim.b * T) * (T > 0.5f ? 1.0f : Lit)));
					Out[3] = Alpha;
				}
			}
			auto* const Img = new cocos2d::Image();
			Img->initWithRawData(Pixels.data(), Pixels.size(), Size, Size, 8);
			cocos2d::Texture2D* const Texture = cocos2d::Director::getInstance()->getTextureCache()->addImage(Img, Key);
			Img->release();
			return Texture;
		}

		/** "scorch": the crater (the tileset's patches, darkened, with a soft bowl) and, with "pieces", a few bits of debris lying in it. */
		void PlayScorch(const model::IConfigNode& InNode, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const float InDelay)
		{
			DepthLook& Depth = GameContext::Get<DepthLook>();
			std::string Tileset = Depth.GetLevelTileset();
			ScorchStyle Style = GetScorchStyle(Tileset);
			const float Diameter = InNode.GetValueOr("diameter_tiles", 1.35f) * TileSize * 1.4f;
			// the oldest marks go first when there are too many
			int Count = 0;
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
			// the shallow crater: a darkened ground patch, a soft rim darkest on the sun side, a lighter muted bowl tinted with the ground
			const GLubyte Strength = static_cast<GLubyte>(InNode.GetValueOr("opacity", 190));
			const bool bSnow = Tileset == "snow";
			const float Unit = Diameter / (1.35f * TileSize) * (bSnow ? 0.85f : 1.0f);
			const std::string PatchBase = Tileset.empty() ? "field" : Tileset;
			const auto AddPatch = [&](const float InTiles, const cocos2d::Color3B& InColor, const float InOpacity, const int InZ)
			{
				cocos2d::SpriteFrame* const Frame = cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(PatchBase + "/decor_patch0" + std::to_string(cocos2d::RandomHelper::random_int(0, 2)));
				if (!Frame)
				{
					return;
				}
				auto* const Patch = cocos2d::Sprite::createWithSpriteFrame(Frame);
				Patch->setScale(InTiles * Unit * TileSize / Patch->getContentSize().width);
				Patch->setRotation(cocos2d::RandomHelper::random_real(0.0f, 360.0f));
				Patch->setColor(InColor);
				Patch->setOpacity(static_cast<GLubyte>(InOpacity * static_cast<float>(Strength) / 190.0f * 255.0f));
				Group->addChild(Patch, InZ);
			};
			const cocos2d::Color3B Bowl = bSnow ? cocos2d::Color3B(104, 118, 148) : Mix(cocos2d::Color3B(86, 64, 40), Style.Ground, 0.6f, 0.48f);
			const cocos2d::Color3B RimColor = bSnow ? cocos2d::Color3B(48, 58, 84) : Mix(cocos2d::Color3B(44, 32, 22), Style.Ground, 0.15f, 1.0f);
			auto* const Crater = cocos2d::Sprite::createWithTexture(MakeCraterTexture(PatchBase, cocos2d::RandomHelper::random_int(0, 3), Bowl, RimColor, bSnow ? 0.62f : 0.78f));
			Crater->setBlendFunc(cocos2d::BlendFunc::ALPHA_NON_PREMULTIPLIED);
			Crater->setScale(1.45f * Unit * TileSize / 256.0f);
			Crater->setRotation(cocos2d::RandomHelper::random_real(0.0f, 360.0f));
			Crater->setOpacity(static_cast<GLubyte>(std::min(255.0f, 255.0f * static_cast<float>(Strength) / 190.0f)));
			Group->addChild(Crater, 1);
			const float Hold = InNode.GetValueOr("seconds", 25.0f);
			const float Fade = cocos2d::RandomHelper::random_real(InNode.GetValueOr("fade_min", 30.0f), InNode.GetValueOr("fade_max", 70.0f));
			Group->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(InDelay), cocos2d::FadeIn::create(0.05f),
				cocos2d::DelayTime::create(Hold), cocos2d::FadeOut::create(Fade), cocos2d::RemoveSelf::create(), nullptr));
		}

		/** "decal": a mark left on the ground (random turn), fading out over its seconds. */
		void PlayDecal(const model::IConfigNode& InNode, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const float InDelay)
		{
			// "scorch" is drawn here: one soft round blot per mark, "diameter_tiles" across.
			const std::string FrameName = InNode.GetValueOr("frame", std::string());
			cocos2d::Sprite* Mark = nullptr;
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
			const int Opacity = InNode.GetValueOr("opacity", 200);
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
		ResourceManager& Resources = GameContext::Get<ResourceManager>();
		const FPersistentString Path = Resources.ResolvePath(ids::configs::Effects, model::ResourceKind::Config);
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
		float DropSeconds = 0.0f;
		if (const model::IConfigNode* const DropNode = InDefinition.FindChild("drop"))
		{
			PlayDrop(*DropNode, InParent, InPosition, InShotDirection);
			DropSeconds = DropNode->GetValueOr("seconds", 0.1f);
		}
		if (const model::IConfigNode* const DecalNode = InDefinition.FindChild("decal"))
		{
			PlayDecal(*DecalNode, InParent, InPosition, DropSeconds);
		}
		EffectStyle Style = InStyle;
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
			model::PointLightDef Light = model::PointLightDef::FromNode(*LightNode);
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
		SpriteLight& Light = GameContext::Get<SpriteLight>();
		if (!InDef.IsValid() || !Light.IsEnabled())
		{
			return;
		}
		const float Radius = InDef.RadiusTiles * TileSize;
		const cocos2d::Vec2 Center = InParent.convertToWorldSpace(InPosition);
		const cocos2d::Vec2 Edge = InParent.convertToWorldSpace(InPosition + cocos2d::Vec2(Radius, 0.0f));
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
uniform float u_broken;  // above 0: large chunks are broken away, leaving an irregular fragment
float hash(vec2 p)
{
	return fract(sin(dot(p + u_ground.xy + u_broken, vec2(127.1, 311.7))) * 43758.5453);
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
	float lump = mix(1.0, smoothstep(0.46, 0.54, noise(l * 2.4 + 5.0) * 0.75 + noise(l * 5.0) * 0.25), u_broken);
	float sunk = smoothstep(0.0, 0.45, l.y) * lump;                // the lower edge fades into the bowl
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
		void CharPart(cocos2d::Sprite& InPart, const cocos2d::Color3B& InGround, const bool bInBroken)
		{
			cocos2d::GLProgram* Program = cocos2d::GLProgramCache::getInstance()->getGLProgram(CharKey);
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
			cocos2d::Rect Rect = Frame->getRectInPixels();
			if (Frame->isRotated())
			{
				std::swap(Rect.size.width, Rect.size.height);
			}
			const float Wide = static_cast<float>(Texture->getPixelsWide());
			const float High = static_cast<float>(Texture->getPixelsHigh());
			const float Scale = 1.0f;
			const bool bPlain = true;
			auto* const State = cocos2d::GLProgramState::create(Program);
			State->setUniformVec4("u_rect", cocos2d::Vec4(Rect.origin.x * Scale / Wide, Rect.origin.y * Scale / High, Rect.size.width * Scale / Wide, Rect.size.height * Scale / High));
			State->setUniformVec3("u_ground", cocos2d::Vec3(InGround.r / 255.0f, InGround.g / 255.0f, InGround.b / 255.0f));
			State->setUniformFloat("u_feather", bPlain ? 1.0f : 0.0f);
			State->setUniformFloat("u_broken", bInBroken ? 1.0f : 0.0f);
			InPart.setBlendFunc(cocos2d::BlendFunc::ALPHA_PREMULTIPLIED);
			InPart.setGLProgramState(State);
		}
	}

	namespace
	{
		const char* const TearKey = "wreck_hull_torn";
		const char* const TearFragment = R"GLSL(
#ifdef GL_ES
precision mediump float;
#endif
varying vec4 v_fragmentColor;
varying vec2 v_texCoord;
uniform vec4 u_rect;
uniform vec3 u_ground;
uniform float u_seed;
float hash(vec2 p)
{
	return fract(sin(dot(p + u_seed, vec2(127.1, 311.7))) * 43758.5453);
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
	float n = noise(l * 7.0) * 0.65 + noise(l * 17.0) * 0.35;
	float big = noise(l * 3.5 + 1.3);
	float e = edge + (n - 0.5) * 0.5 + (big - 0.5) * 0.7;     // the outline wobbles strongly: no straight cuts
	float crack = 1.0 - smoothstep(0.0, 0.05, abs(noise(l * 4.0 + 8.1) - 0.5));  // cracks split the hull into pieces
	float hole = step(0.72, noise(l * 9.0 + 3.7));
	float lump = smoothstep(0.12, 0.22, noise(l * 2.6 + u_seed) * 0.7 + noise(l * 6.0) * 0.3);  // large chunks broken away
	float a = c.a * smoothstep(0.12, 0.2, e) * lump * (1.0 - crack * 0.9) * v_fragmentColor.a;
	vec3 rgb = c.rgb / max(c.a, 0.01);
	float g = dot(rgb, vec3(0.3, 0.59, 0.11));
	vec3 col = mix(rgb, vec3(g), 0.88);
	col = mix(col, u_ground * 0.5, 0.25) * 0.45;
	gl_FragColor = vec4(col * a, a);
}
)GLSL";
	}

	void TearWreckHull(cocos2d::Sprite& InHull)
	{
		cocos2d::GLProgram* Program = cocos2d::GLProgramCache::getInstance()->getGLProgram(TearKey);
		if (!Program)
		{
			Program = cocos2d::GLProgram::createWithByteArrays(cocos2d::ccPositionTextureColor_vert, TearFragment);
			if (!Program)
			{
				return;
			}
			cocos2d::GLProgramCache::getInstance()->addGLProgram(Program, TearKey);
		}
		cocos2d::Texture2D* const Texture = InHull.getTexture();
		const cocos2d::SpriteFrame* const Frame = InHull.getSpriteFrame();
		if (!Texture || !Frame)
		{
			return;
		}
		cocos2d::Rect Rect = Frame->getRectInPixels();
		if (Frame->isRotated())
		{
			std::swap(Rect.size.width, Rect.size.height);
		}
		const float Wide = static_cast<float>(Texture->getPixelsWide());
		const float High = static_cast<float>(Texture->getPixelsHigh());
		const float Scale = 1.0f;
		const cocos2d::Color3B Ground = GetScorchStyle(GameContext::Get<DepthLook>().GetLevelTileset()).Ground;
		auto* const State = cocos2d::GLProgramState::create(Program);
		State->setUniformVec4("u_rect", cocos2d::Vec4(Rect.origin.x * Scale / Wide, Rect.origin.y * Scale / High, Rect.size.width * Scale / Wide, Rect.size.height * Scale / High));
		State->setUniformVec3("u_ground", cocos2d::Vec3(Ground.r / 255.0f, Ground.g / 255.0f, Ground.b / 255.0f));
		State->setUniformFloat("u_seed", cocos2d::RandomHelper::random_real(0.0f, 50.0f));
		InHull.setBlendFunc(cocos2d::BlendFunc::ALPHA_PREMULTIPLIED);
		InHull.setGLProgramState(State);
	}

	void SettleWreckPart(cocos2d::Sprite& InPart, const float InHoldSeconds, const bool bInBroken)
	{
		const std::string Tileset = GameContext::Get<DepthLook>().GetLevelTileset();
		const cocos2d::Color3B Ground = GetScorchStyle(Tileset).Ground;
		const float Width = InPart.getContentSize().width * std::abs(InPart.getScaleX());
		// charred: a strong dark multiply with the colour pulled toward the ground, so it reads as a dark part lying in the hole
		InPart.setColor(cocos2d::Color3B::WHITE);
		CharPart(InPart, Ground, bInBroken);
		InPart.setOpacity(235);
		InPart.setCascadeOpacityEnabled(true);
		InPart.setLocalZOrder(view::cocos::GetZOrder(model::RenderLayer::Debris));
		(void)Width;
		const float Fade = cocos2d::RandomHelper::random_real(30.0f, 70.0f);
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
		auto Ring = cocos2d::DrawNode::create();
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

		auto CurrentSprite = cocos2d::Sprite::createWithSpriteFrame(CurrentFrame);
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
