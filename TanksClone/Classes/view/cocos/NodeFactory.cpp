#include "view/cocos/NodeFactory.h"

#include "view/cocos/ConfigColor.h"
#include "ui/CocosConvert.h"
#include "view/cocos/HeadlessVisuals.h"

#include <algorithm>
#include <array>
#include <limits>
#include <string>
#include "model/base/Log.h"
#include "ui/UIImageView.h"
#include "core/ConfigReader.h"
#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ObjectCast.h"
#include "core/ResourceIds.h"
#include "view/cocos/fx/GroundShadow.h"
#include "view/cocos/NodeFactory.h"
#include "game/objects/Pickup.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/TankLoader.h"
#include "game/objects/Wall.h"
#include "model/base/JsonValue.h"
#include "model/render/DepthHeights.h"
#include "services/ConfigRefs.h"
#include "services/ResourceManager.h"
#include "view/cocos/FrameLookup.h"
#include "templates/TContainers.h"
#include "ui/RenderOrder.h"

namespace game::view::cocos
{
namespace
{

	constexpr float DefaultAnimationFrameDelay{ 0.15f };

	// Applies one named parameter of the object description to a Node.
	// Returns true if the value was applied.
	// Setters get the node together with the type the factory created it as, so no setter has to guess the type.
	using ParamSetter = bool (*)(const model::JsonValue& InData, cocos2d::Node* InNode, ENodeType InNodeType);

	bool IsNumber(const model::JsonValue& InValue)
	{
		return InValue.IsNumber();
	}

	bool SetZOrder(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (InData.GetType() != model::JsonValue::Type::Int)
		{
			return false;
		}
		InNode->setLocalZOrder(InData.AsInt());
		return true;
	}

	bool SetLayer(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		model::RenderLayer Layer{ model::RenderLayer::Floor };
		if (InData.GetType() != model::JsonValue::Type::String || !model::FindRenderLayer(InData.AsString(), Layer))
		{
			return false;
		}
		InNode->setLocalZOrder(view::cocos::GetZOrder(Layer));
		return true;
	}

	bool SetPosition(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (!InData.IsArray() || InData.GetArray().Size() < 2)
		{
			return false;
		}
		InNode->setPosition(ToCocos(DataConverter::ValueToVec2(InData)));
		return true;
	}

	// Position as a fraction of the visible area: [0.5, 0.5] is the screen center.
	bool SetPositionNormalized(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (!InData.IsArray() || InData.GetArray().Size() < 2)
		{
			return false;
		}

		const cocos2d::Vec2 Fraction{ ToCocos(DataConverter::ValueToVec2(InData)) };
		const cocos2d::Size VisibleSize{ cocos2d::Director::getInstance()->getVisibleSize() };
		const cocos2d::Vec2 CurrentOrigin{ cocos2d::Director::getInstance()->getVisibleOrigin() };
		InNode->setPosition(CurrentOrigin.x + VisibleSize.width * Fraction.x, CurrentOrigin.y + VisibleSize.height * Fraction.y);
		return true;
	}

	bool SetScale(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (InData.IsArray())
		{
			if (InData.GetArray().Size() < 2)
			{
				return false;
			}
			const cocos2d::Vec2 Scale{ ToCocos(DataConverter::ValueToVec2(InData)) };
			InNode->setScaleX(Scale.x);
			InNode->setScaleY(Scale.y);
			return true;
		}
		if (IsNumber(InData))
		{
			InNode->setScale(InData.AsFloat());
			return true;
		}
		return false;
	}

	bool SetName(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (!InData.IsString())
		{
			return false;
		}
		InNode->setName(InData.AsString());
		return true;
	}

	bool SetTag(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (InData.GetType() != model::JsonValue::Type::Int)
		{
			return false;
		}
		InNode->setTag(InData.AsInt());
		return true;
	}

	bool SetColor(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (!InData.IsArray() || InData.GetArray().Size() < 3)
		{
			return false;
		}
		InNode->setColor(ToColor3B(InData));
		return true;
	}

	bool SetRotation(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (!IsNumber(InData))
		{
			return false;
		}
		InNode->setRotation(InData.AsFloat());
		return true;
	}

	const std::string HullSuffix{ "_hull" };
	const std::string TurretSuffix{ "_turret" };
	const std::string TurretNodeName{ "turret" };
	constexpr int TurretZ{ 10 }; // the top layer: above the hull and every overlay of view::cocos::TankLook
	constexpr int TrackZ{ -1 };
	const std::array<std::string, 2> TrackSides{ "left", "right" };
	const std::string TrackNodePrefix{ "track_" };
	const std::string MoveFramePattern{ "anim_%d" };

	std::string TrackNodeName(const std::string& InSide)
	{
		return TrackNodePrefix + InSide;
	}

	bool HasTrackLayers(const cocos2d::Node* const InNode)
	{
		return InNode->getChildByName(TrackNodeName(TrackSides.front())) != nullptr;
	}

	void AddTrackLayers(cocos2d::Sprite* const InHull, const std::string& InPath)
	{
		cocos2d::SpriteFrameCache* const FrameCache = cocos2d::SpriteFrameCache::getInstance();
		for (const std::string& Side : TrackSides)
		{
			InHull->removeChildByName(TrackNodeName(Side));
			cocos2d::SpriteFrame* const FirstFrame = FrameCache->getSpriteFrameByName(InPath + "_" + TrackNodeName(Side) + "_1");
			if (!FirstFrame)
			{
				continue;
			}
			cocos2d::Sprite* const Track = cocos2d::Sprite::createWithSpriteFrame(FirstFrame);
			Track->setName(TrackNodeName(Side));
			Track->setAnchorPoint(cocos2d::Vec2::ZERO);
			InHull->addChild(Track, TrackZ);
		}
	}

	cocos2d::Action* CreatePausedLoop(const TArray<cocos2d::SpriteFrame*>& InFrames, const float InDelay)
	{
		cocos2d::Animation* const CurrentAnimation = cocos2d::Animation::create();
		for (cocos2d::SpriteFrame* const Frame : InFrames)
		{
			CurrentAnimation->addSpriteFrame(Frame);
		}
		CurrentAnimation->setDelayPerUnit(InDelay);
		CurrentAnimation->setLoops(std::numeric_limits<unsigned int>::max());
		cocos2d::Action* const Result = cocos2d::Speed::create(cocos2d::Animate::create(CurrentAnimation), 0.0f);
		Result->setTag(ToTag(EActionTag::Animation));
		return Result;
	}

	// Each track layer runs its own frames: the move pattern with "anim_%d" swapped for "track_<side>_%d".
	bool SetTrackAnimations(cocos2d::Node* const InHull, const std::string& InMovePattern, const float InDelay)
	{
		const size_t PatternAt{ InMovePattern.find(MoveFramePattern) };
		if (PatternAt == std::string::npos)
		{
			return false;
		}
		cocos2d::SpriteFrameCache* const FrameCache = cocos2d::SpriteFrameCache::getInstance();
		for (const std::string& Side : TrackSides)
		{
			cocos2d::Node* const Track = InHull->getChildByName(TrackNodeName(Side));
			if (!Track)
			{
				continue;
			}
			std::string Pattern{ InMovePattern };
			Pattern.replace(PatternAt, MoveFramePattern.size(), TrackNodeName(Side) + "_%d");
			TArray<cocos2d::SpriteFrame*> Frames;
			while (cocos2d::SpriteFrame* const Frame = FrameCache->getSpriteFrameByName(cocos2d::StringUtils::format(Pattern.c_str(), static_cast<int>(Frames.Size()) + 1)))
			{
				Frames.PushBack(Frame);
			}
			if (!Frames.IsEmpty())
			{
				Track->runAction(CreatePausedLoop(Frames, InDelay));
			}
		}
		return true;
	}

	bool SetTexture(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (!InData.IsString())
		{
			return false;
		}

		const std::string Path{ InData.AsString() };
		cocos2d::SpriteFrame* CurrentSpriteFrame{ cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Path) };
		if (!CurrentSpriteFrame && !cocos2d::FileUtils::getInstance()->isFileExist(Path))
		{
			CurrentSpriteFrame = view::cocos::FindFrame(Path);
		}

		if (AreVisualsHeadless() && InNodeType == ENodeType::Sprite)
		{
			cocos2d::SpriteFrameCache* const Cache = cocos2d::SpriteFrameCache::getInstance();
			cocos2d::SpriteFrame* const SizeFrame = CurrentSpriteFrame ? (Cache->getSpriteFrameByName(Path + HullSuffix) ? Cache->getSpriteFrameByName(Path + HullSuffix) : CurrentSpriteFrame) : nullptr;
			if (SizeFrame)
			{
				InNode->setContentSize(SizeFrame->getRect().size);
			}
			return true;
		}

		switch (InNodeType)
		{
		case ENodeType::ImageView:
		{
			auto CurrentImageView{ static_cast<cocos2d::ui::ImageView*>(InNode) };
			if (CurrentSpriteFrame)
			{
				CurrentImageView->loadTexture(CurrentSpriteFrame);
			}
			else
			{
				CurrentImageView->loadTexture(Path);
			}
			return true;
		}
		case ENodeType::Sprite:
		{
			auto CurrentSprite{ static_cast<cocos2d::Sprite*>(InNode) };
			// The atlas is loaded once the main frame is found; asking the cache directly keeps objects without layers quiet.
			cocos2d::SpriteFrameCache* const FrameCache = cocos2d::SpriteFrameCache::getInstance();
			cocos2d::SpriteFrame* const HullFrame = CurrentSpriteFrame ? FrameCache->getSpriteFrameByName(Path + HullSuffix) : nullptr;
			cocos2d::SpriteFrame* const TurretFrame = HullFrame ? FrameCache->getSpriteFrameByName(Path + TurretSuffix) : nullptr;
			if (HullFrame && TurretFrame)
			{
				// A tank drawn in two layers: the hull (which animates) and the turret above it, so the turret can be animated on its own.
				CurrentSprite->setSpriteFrame(HullFrame);
				CurrentSprite->removeChildByName(TurretNodeName);
				cocos2d::Sprite* const Turret = cocos2d::Sprite::createWithSpriteFrame(TurretFrame);
				Turret->setName(TurretNodeName);
				Turret->setAnchorPoint(cocos2d::Vec2::ZERO);
				CurrentSprite->addChild(Turret, TurretZ);
				AddTrackLayers(CurrentSprite, Path);
				CurrentSprite->setCascadeOpacityEnabled(true);
				CurrentSprite->setCascadeColorEnabled(true);
			}
			else if (CurrentSpriteFrame)
			{
				CurrentSprite->setSpriteFrame(CurrentSpriteFrame);
			}
			else
			{
				// Not a frame from the sprite cache: treat it as a texture file path.
				CurrentSprite->setTexture(Path);
			}
			return true;
		}
		default:
			break;
		}
		return false;
	}

	// {"name": "tank_anim_%d", "frames_count": 7, "delay": 0.15}
	// Frames are numbered from 1. The animation is created paused (speed 0):
	// the movable object speeds it up while moving.
	bool SetMoveAnimation(const model::JsonValue& InData, cocos2d::Node* const InNode, [[maybe_unused]] const ENodeType InNodeType)
	{
		if (!InData.IsObject())
		{
			return false;
		}

		const model::JsonValue* const Name = InData.GetMembers().Find("name");
		const model::JsonValue* const FrameCount = InData.GetMembers().Find("frames_count");
		if (!Name || !FrameCount)
		{
			return false;
		}

		const model::JsonValue* const Delay = InData.GetMembers().Find("delay");
		const float CurrentDelay{ Delay ? Delay->AsFloat() : DefaultAnimationFrameDelay };

		const std::string Pattern{ Name->AsString() };
		const int CurrentCount{ FrameCount->AsInt() };
		if (HasTrackLayers(InNode))
		{
			return SetTrackAnimations(InNode, Pattern, CurrentDelay);
		}

		TArray<cocos2d::SpriteFrame*> Frames;
		for (int Index = 1; Index <= CurrentCount; ++Index)
		{
			if (cocos2d::SpriteFrame* const CurrentFrame = view::cocos::FindFrame(cocos2d::StringUtils::format(Pattern.c_str(), Index)))
			{
				Frames.PushBack(CurrentFrame);
			}
		}
		if (Frames.IsEmpty())
		{
			return false;
		}
		InNode->runAction(CreatePausedLoop(Frames, CurrentDelay));
		return true;
	}

	const TArray<std::pair<const char*, ParamSetter>>& ParamSetters()
	{
		static const TArray<std::pair<const char*, ParamSetter>> SETTERS = {
			{ "zorder", &SetZOrder },
			{ "layer", &SetLayer },
			{ "position", &SetPosition },
			{ "position_normalized", &SetPositionNormalized },
			{ "scale", &SetScale },
			{ "name", &SetName },
			{ "tag", &SetTag },
			{ "texture_path", &SetTexture },
			{ "color", &SetColor },
			{ "rotation", &SetRotation },
			{ "move_animation", &SetMoveAnimation }
		};
		return SETTERS;
	}

} // namespace

void PulseNode(cocos2d::Node& InNode)
{
	const float Scale{ InNode.getScale() };
	InNode.runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(
		cocos2d::ScaleTo::create(0.5f, Scale * 1.15f),
		cocos2d::ScaleTo::create(0.5f, Scale),
		nullptr)));
}

void AttachGroundShadow(const model::JsonValue::Object& InData, const ENodeType InNodeType, cocos2d::Node& InNode)
{
	model::EDepthCaster Caster{ model::EDepthCaster::Bullet };
	const std::string Key{ DataConverter::GetString(InData, "shadow_caster", "") };
	if (Key.empty() || InNodeType != ENodeType::Sprite)
	{
		return;
	}
	if (!model::DepthHeights::FindCaster(Key, Caster))
	{
		model::Log::Error("NodeFactory: unknown shadow_caster %s", Key.c_str());
		return;
	}
	view::cocos::GroundShadow::Attach(static_cast<cocos2d::Sprite&>(InNode), Caster);
}

void DecorateNode(const EObjectType InType, const model::JsonValue::Object& InData, const ENodeType InNodeType, cocos2d::Node& InNode)
{
	if (AreVisualsHeadless())
	{
		return;
	}
	if (InType == EObjectType::Pickup)
	{
		PulseNode(InNode);
	}
	AttachGroundShadow(InData, InNodeType, InNode);
}

cocos2d::Node* CreateNode(const ENodeType InType, const model::JsonValue::Object& InData, cocos2d::Node* const InParent)
{
	cocos2d::Node* Result{ nullptr };

	switch (InType)
	{
	case ENodeType::Sprite:
	{
		if (AreVisualsHeadless())
		{
			// A colored rectangle of the frame's size (colored by the factory): enough to watch a headless run.
			cocos2d::LayerColor* const Box = cocos2d::LayerColor::create(cocos2d::Color4B::WHITE);
			Box->setIgnoreAnchorPointForPosition(false);
			Box->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
			Result = Box;
			break;
		}
		Result = cocos2d::Sprite::create();
		break;
	}
	case ENodeType::Node:
	{
		Result = cocos2d::Node::create();
		break;
	}
	default:
		model::Log::Error("NodeFactory: node type %d is not built for game objects", static_cast<int>(InType));
		break;
	}

	if (Result && InParent)
	{
		InParent->addChild(Result);
		SetObjectParams(InData, Result, InType);
	}
	return Result;
}

void ColorHeadlessNode(cocos2d::Node& InNode, const EObjectType InType, const ETeam InTeam)
{
	cocos2d::Color3B Color(200, 200, 200);
	switch (InType)
	{
	case EObjectType::Vehicle:
		Color = InTeam == ETeam::Player ? cocos2d::Color3B(60, 200, 60) : cocos2d::Color3B(210, 60, 60);
		break;
	case EObjectType::Bullet:
		Color = cocos2d::Color3B(255, 230, 60);
		break;
	case EObjectType::Wall:
		Color = cocos2d::Color3B(150, 100, 60);
		break;
	case EObjectType::Pickup:
		Color = cocos2d::Color3B(60, 200, 230);
		break;
	default:
		break;
	}
	InNode.setColor(Color);
}

void ResetNode(cocos2d::Node& InNode)
{
	InNode.removeFromParent();
	InNode.removeAllChildren();
	InNode.stopAllActions();
	InNode.unscheduleAllCallbacks();
	InNode.setVisible(true);
	InNode.setPosition(0.0f, 0.0f);
	InNode.setRotation(0.0f);
	InNode.setScale(1.0f);
	InNode.setOpacity(255);
	InNode.setColor(cocos2d::Color3B::WHITE);
	InNode.setLocalZOrder(0);
	InNode.setName("");
	InNode.setTag(cocos2d::Node::INVALID_TAG);
	if (auto* const Sprite = dynamic_cast<cocos2d::Sprite*>(&InNode))
	{
		Sprite->setFlippedX(false);
		Sprite->setFlippedY(false);
	}
}

cocos2d::Node* ReuseNode(cocos2d::Node& InNode, const ENodeType InType, const model::JsonValue::Object& InData, cocos2d::Node* const InParent)
{
	if (!InParent)
	{
		return nullptr;
	}
	ResetNode(InNode);
	InParent->addChild(&InNode);
	SetObjectParams(InData, &InNode, InType);
	return &InNode;
}

void SetObjectParams(const model::JsonValue::Object& InData, cocos2d::Node* const InNode, const ENodeType InNodeType)
{
	for (const auto& Setter : ParamSetters())
	{
		const std::string_view Key{ Setter.first };
		if (AreVisualsHeadless() && (Key == "color" || Key == "move_animation"))
		{
			continue;
		}
		if (const model::JsonValue* const Value = InData.Find(Setter.first))
		{
			Setter.second(*Value, InNode, InNodeType);
		}
	}
}

} // namespace game::view::cocos
