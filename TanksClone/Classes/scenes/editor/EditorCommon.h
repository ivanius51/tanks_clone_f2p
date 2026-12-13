#pragma once

#include <string>
#include <string_view>

#include "cocos2d.h"

#include "core/GameContext.h"
#include "services/StringsManager.h"
#include "services/UiStyle.h"
#include "ui/CocosConvert.h"
#include "ui/LayoutWidget.h"

namespace game::view::cocos::editor
{
constexpr std::string_view ShowEnemiesKey{ "total_enemies" };
constexpr float SelectedRowOpacity{ 0.8f };

inline const viewmodel::EditorStyle& Style()
{
	return GameContext::Get<UiStyle>().GetEditor();
}

inline std::string Text(const std::string& InId)
{
	return GameContext::Get<StringsManager>().GetString(InId);
}

inline cocos2d::Color4F Paint(const model::Color& InColor)
{
	return cocos2d::Color4F(ToCocos(InColor));
}

/** One line of a dock list: a name, a value and a highlight when it is the chosen one. */
inline void SetRow(LayoutWidget* const InRow, const std::string& InText, const std::string& InValue, const bool bInSelected, const LayoutWidget::ClickAction& InAction)
{
	InRow->SetText("text", InText);
	InRow->SetText("value", InValue);
	InRow->SetPartOpacity("background", bInSelected ? SelectedRowOpacity : 0.0f);
	InRow->SetClickHandler(InAction);
}
} // namespace game::view::cocos::editor
