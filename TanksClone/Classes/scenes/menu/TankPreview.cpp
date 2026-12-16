#include "scenes/menu/TankPreview.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/ObjectsFactory.h"
#include "services/ResourceManager.h"
#include "ui/Widgets.h"
#include "view/cocos/CocosObjectVisual.h"

namespace game::view::cocos
{

namespace
{
	constexpr float PreviewSize{ 130.0f };
	constexpr float PreviewTiles{ 1.1f };

	constexpr float HatchFrameSeconds{ 0.07f };
	constexpr int HatchActionTag{ 0x4841 };

	cocos2d::SpriteFrame* FindHatchFrame(const int InFrame)
	{
		// the closed hatch is the plain turret picture
		const std::string Name{ InFrame >= TankPreview::HatchFrames ? "player_tank_turret" : "player_tank_turret_hatch_" + std::to_string(InFrame) };
		return cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(Name);
	}

	/** The turret sprite, when it is the plain dome the hatch pictures belong to (or one of them). */
	cocos2d::Sprite* FindHatchTurret(const FVehicleHandle& InTank)
	{
		CocosObjectVisual* const Visual{ InTank ? static_cast<CocosObjectVisual*>(InTank->GetVisual()) : nullptr };
		cocos2d::Node* const Hull{ Visual ? Visual->GetNode() : nullptr };
		auto* const Turret{ Hull ? dynamic_cast<cocos2d::Sprite*>(Hull->getChildByName("turret")) : nullptr };
		if (!Turret)
		{
			return nullptr;
		}
		// the cannon turret (the player's default weapon) wears the same dome as the closed hatch
		if (cocos2d::SpriteFrame* const Cannon = cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName("player_tank_turret_cannon"); Cannon && Turret->getSpriteFrame() == Cannon)
		{
			return Turret;
		}
		for (int Frame = 1; Frame <= TankPreview::HatchFrames; ++Frame)
		{
			cocos2d::SpriteFrame* const Known{ FindHatchFrame(Frame) };
			if (!Known)
			{
				return nullptr;
			}
			if (Turret->getSpriteFrame() == Known)
			{
				return Turret;
			}
		}
		return nullptr;
	}

	cocos2d::Vec2 CenterInScene(cocos2d::Node& InScene, cocos2d::Node& InNode)
	{
		const cocos2d::Size Size{ InNode.getContentSize() };
		const cocos2d::Vec2 Anchor{ InNode.getAnchorPoint() };
		const cocos2d::Vec2 Center((0.5f - Anchor.x) * Size.width, (0.5f - Anchor.y) * Size.height);
		const cocos2d::Vec2 Local{ InNode.getPosition() + cocos2d::Vec2(Center.x * InNode.getScaleX(), Center.y * InNode.getScaleY()) };
		return InScene.convertToNodeSpace(InNode.getParent()->convertToWorldSpace(Local));
	}
}

cocos2d::Node* TankPreview::CreateStage()
{
	cocos2d::Node* const Stage{ cocos2d::Node::create() };
	Stage->setScale(PreviewSize * widgets::GetUiScale() / (TileSize * PreviewTiles));
	return Stage;
}

FVehicleHandle TankPreview::CreateTank(cocos2d::Node& InStage, const int InColorSlot, const std::string& InName)
{
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ 0.0f, 0.0f }));
	Overrides.InsertOrAssign("name", model::JsonValue(InName));
	Overrides.InsertOrAssign("color_slot", model::JsonValue(InColorSlot));
	FVehicleHandle Tank{ GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(GameContext::Get<ResourceManager>().ResolvePath(ids::configs::PlayerTank, model::ResourceKind::Config).View(), &InStage, Overrides) };
	if (Tank)
	{
		Tank->SetFrozen(true);
		Tank->SetPosition(model::Vec2f{ 0.0f, 0.0f });
		Tank->GetAttachments().SetActive("shadow", false);
		Tank->GetAttachments().SetActive("tilt", false);
		Tank->GetAttachments().Pulse("light");
	}
	return Tank;
}

void TankPreview::SetHatch(const FVehicleHandle& InTank, const int InFrame)
{
	if (cocos2d::Sprite* const Turret = FindHatchTurret(InTank))
	{
		Turret->stopActionByTag(HatchActionTag);
		if (cocos2d::SpriteFrame* const Frame = FindHatchFrame(std::clamp(InFrame, 1, HatchFrames)))
		{
			Turret->setSpriteFrame(Frame);
		}
	}
}

void TankPreview::PlayHatch(const FVehicleHandle& InTank, const bool bInOpen)
{
	cocos2d::Sprite* const Turret = FindHatchTurret(InTank);
	if (!Turret)
	{
		return;
	}
	Turret->stopActionByTag(HatchActionTag);
	cocos2d::Vector<cocos2d::FiniteTimeAction*> Steps;
	for (int Step = 0; Step < HatchFrames; ++Step)
	{
		const int Frame{ bInOpen ? HatchFrames - Step : Step + 1 };
		Steps.pushBack(cocos2d::CallFunc::create([Turret, Frame]()
			{
				if (cocos2d::SpriteFrame* const Shown = FindHatchFrame(Frame))
				{
					Turret->setSpriteFrame(Shown);
				} }));
		Steps.pushBack(cocos2d::DelayTime::create(HatchFrameSeconds));
	}
	cocos2d::Sequence* const Play{ cocos2d::Sequence::create(Steps) };
	Play->setTag(HatchActionTag);
	Turret->runAction(Play);
}

void TankPreview::PosePart(const FVehicleHandle& InTank, const float InHullOpacity, const float InTurretOpacity, const float InTurretOffset, const float InStageScale)
{
	CocosObjectVisual* const Visual{ InTank ? static_cast<CocosObjectVisual*>(InTank->GetVisual()) : nullptr };
	cocos2d::Node* const Hull{ Visual ? Visual->GetNode() : nullptr };
	cocos2d::Node* const Turret{ Hull ? Hull->getChildByName("turret") : nullptr };
	if (!Hull)
	{
		return;
	}
	InTank->SetVisualOpacity(1.0f);
	if (!Turret)
	{
		InTank->SetVisualOpacity(InHullOpacity);
		return;
	}
	// The hull's opacity cascades to everything on it; the turret then takes its own back, so each part fades on its own.
	Hull->setOpacity(static_cast<GLubyte>(std::clamp(InHullOpacity, 0.0f, 1.0f) * 255.0f));
	Turret->setOpacity(static_cast<GLubyte>(std::clamp(InTurretOpacity, 0.0f, 1.0f) * 255.0f));
	Turret->updateDisplayedOpacity(255);
	// Shifted by an additional transform, which leaves the position the tank look set untouched.
	const float Local{ InTurretOffset / std::max(0.001f, InStageScale * std::abs(Hull->getScaleX())) };
	Turret->setAdditionalTransform(cocos2d::AffineTransformMake(1.0f, 0.0f, 0.0f, 1.0f, Local, 0.0f));
}

void TankPreview::Center(cocos2d::Node& InScene, cocos2d::Node& InSlot, cocos2d::Node& InStage, const FVehicleHandle& InTank)
{
	const cocos2d::Vec2 SlotCenter{ CenterInScene(InScene, InSlot) };
	CocosObjectVisual* const Visual{ InTank ? static_cast<CocosObjectVisual*>(InTank->GetVisual()) : nullptr };
	if (!Visual || !Visual->GetNode())
	{
		InStage.setPosition(SlotCenter);
		return;
	}
	cocos2d::Node* const Tank{ Visual->GetNode() };
	const model::Vec2f VisualSize{ Visual->GetSize() };
	const cocos2d::Vec2 Anchor{ Tank->getAnchorPoint() };
	const cocos2d::Vec2 AnchorOffset((0.5f - Anchor.x) * VisualSize.X, (0.5f - Anchor.y) * VisualSize.Y);
	const cocos2d::Vec2 TankCenter{ Tank->getPosition() + cocos2d::Vec2(AnchorOffset.x * Tank->getScaleX(), AnchorOffset.y * Tank->getScaleY()) };
	InStage.setPosition(SlotCenter - cocos2d::Vec2(TankCenter.x * InStage.getScaleX(), TankCenter.y * InStage.getScaleY()));
}
} // namespace game::view::cocos
