#include "scenes/editor/EditorContextMenu.h"

#include <algorithm>

#include "core/ResourceIds.h"
#include "scenes/editor/EditorCommon.h"
#include "ui/ScreenFit.h"
#include "services/HoverManager.h"
#include "ui/WidgetFactory.h"
#include "ui/Widgets.h"

namespace game::view::cocos
{
namespace
{
	constexpr int ZMenu = 30;
}

void EditorContextMenu::Attach(cocos2d::Node* const InParent)
{
	Layer = cocos2d::Node::create();
	InParent->addChild(Layer, ZMenu);
}

void EditorContextMenu::Open(const model::Vec2f& InPoint, const model::EditorMenuContext& InContext, const ActionHandler& InOnAction)
{
	Close();
	Lines.Clear();
	LayoutWidget* const Menu = LayoutWidget::Create(ids::widgets::ContextMenu);
	if (!Menu)
	{
		return;
	}
	TArray<LayoutWidget*> Entries;
	for (const model::EditorMenuItem& Item : model::BuildEditorMenu(InContext))
	{
		if (Item.bSeparatorBefore)
		{
			Menu->AppendWidget(LayoutWidget::Create(ids::widgets::MenuSeparator), true);
		}
		LayoutWidget* const Line = LayoutWidget::Create(ids::widgets::MenuItem);
		Line->SetText("text", editor::Text(std::string(model::GetEditorMenuTextKey(Item.Action))));
		Line->SetPartVisible("key", false);
		if (Item.bChecked)
		{
			Line->SetTextColor("text", widgets::colors::Accent());
			Line->SetPartOpacity("background", 0.6f);
		}
		if (!Item.bEnabled)
		{
			Line->SetPartOpacity("text", 0.4f);
		}
		else
		{
			const model::EditorMenuAction Action = Item.Action;
			Line->SetClickHandler([this, Action, InOnAction]()
				{
				Close();
				InOnAction(Action); });
		}
		Entries.PushBack(Line);
		Lines.EmplaceBack(Item.Action, Line);
		Menu->AppendWidget(Line, true);
	}

	const cocos2d::Size Size = Menu->getContentSize();
	const model::RectF Screen = GetScreenLayout().GetVisibleRect();
	const float Left = std::clamp(InPoint.X, Screen.GetMinX(), std::max(Screen.GetMinX(), Screen.GetMaxX() - Size.width));
	const float Top = std::clamp(InPoint.Y, Screen.GetMinY() + Size.height, Screen.GetMaxY());
	Menu->setPosition(Left + Size.width / 2, Top - Size.height / 2);
	Layer->addChild(Menu);
	GameContext::Get<HoverManager>().SetModalLayer(Entries.IsEmpty() ? 0 : Entries.Front()->GetHoverLayer());
}

void EditorContextMenu::Close()
{
	Lines.Clear();
	GameContext::Get<HoverManager>().SetModalLayer(0);
	if (!Layer)
	{
		return;
	}
	for (cocos2d::Node* const Child : Layer->getChildren())
	{
		Child->setVisible(false);
		Child->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(0.0f), cocos2d::RemoveSelf::create(), nullptr));
	}
}

LayoutWidget* EditorContextMenu::GetLine(const model::EditorMenuAction InAction) const
{
	for (const auto& [Action, Line] : Lines)
	{
		if (Action == InAction)
		{
			return Line;
		}
	}
	return nullptr;
}
} // namespace game::view::cocos
