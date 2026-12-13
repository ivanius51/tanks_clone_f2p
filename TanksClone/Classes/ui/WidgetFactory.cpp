#include "ui/WidgetFactory.h"

#include "core/ResourceIds.h"
#include "core/GameContext.h"
#include "services/InputManager.h"
#include "view/cocos/FrameLookup.h"
#include "cocos2d.h"

namespace game::view::cocos
{

LayoutWidget* WidgetFactory::Create(const std::string_view InId)
{
	return LayoutWidget::Create(InId);
}

LayoutWidget* WidgetFactory::CreateKeycap(const std::string& InKeyName, const std::string& InFrame)
{
	LayoutWidget* const Keycap = LayoutWidget::Create(ids::widgets::Keycap);
	SetKeycap(Keycap, InKeyName, InFrame);
	return Keycap;
}

void WidgetFactory::SetKeycap(LayoutWidget* const InKeycap, const std::string& InKeyName, const std::string& InFrame)
{
	if (!InKeycap)
	{
		return;
	}
	const bool bPicture{ !InFrame.empty() && cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(InFrame) != nullptr }; // probe quietly: a missing prompt is a normal text fallback, not a missing resource;
	if (bPicture)
	{
		InKeycap->SetIconFrame("image", InFrame);
	}
	else if (LayoutWidget* const Cap = InKeycap->FindWidget("cap"))
	{
		Cap->SetText("text", InKeyName);
	}
	InKeycap->SetPartVisible("image", bPicture);
	InKeycap->SetPartVisible("cap", !bPicture);
}

void WidgetFactory::SetKeycap(LayoutWidget* const InKeycap, const model::InputContext InContext, const model::InputAction InAction)
{
	const InputManager& Input{ GameContext::Get<InputManager>() };
	SetKeycap(InKeycap, Input.GetButtonLabel(InContext, InAction), Input.GetButtonIcon(InContext, InAction));
}

LayoutWidget* WidgetFactory::CreateIcon(const std::string& InFrame)
{
	LayoutWidget* const Icon = LayoutWidget::Create(ids::widgets::Icon);
	if (Icon)
	{
		Icon->SetIconFrame("image", InFrame);
	}
	return Icon;
}

} // namespace game::view::cocos
