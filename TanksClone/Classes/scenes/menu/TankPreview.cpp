#include "scenes/menu/TankPreview.h"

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
