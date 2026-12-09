#include "view/cocos/fx/Effects.h"

#include <algorithm>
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

		/** "decal": a mark left on the ground (random turn), fading out over its seconds. */
		void PlayDecal(const model::IConfigNode& InNode, cocos2d::Node& InParent, const cocos2d::Vec2& InPosition, const float InDelay)
		{
			cocos2d::SpriteFrame* const Frame = view::cocos::FindFrame(InNode.GetValueOr("frame", std::string()));
			if (!Frame || view::cocos::IsPlaceholder(Frame))
			{
				return;
			}
			auto* const Mark = cocos2d::Sprite::createWithSpriteFrame(Frame);
			Mark->setPosition(InPosition);
			Mark->setScale(InNode.GetValueOr("scale", 1.0f));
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
