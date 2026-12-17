#include "ui/imgui/WidgetEditPanel.h"

#ifdef TANKS_IMGUI
#include <cstdio>
#include <string>

#include "imgui.h"
#include "viewmodel/WidgetEditSession.h"

namespace game::view::cocos
{
namespace
{
	std::string FormatNumber(const float InValue)
	{
		char Text[32];
		std::snprintf(Text, sizeof(Text), "%g", InValue);
		return Text;
	}

	/** A row "name  <  value  >" whose arrows repeat while held, as ImGui's own arrow buttons do. */
	int StepRow(const char* const InName, const std::string& InValue, const int InId)
	{
		int Direction{ 0 };
		ImGui::PushID(InId);
		ImGui::TextUnformatted(InName);
		ImGui::SameLine(150.0f);
		ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
		if (ImGui::ArrowButton("##less", ImGuiDir_Left))
		{
			Direction = -1;
		}
		ImGui::SameLine();
		ImGui::Text("%-9s", InValue.c_str());
		ImGui::SameLine();
		if (ImGui::ArrowButton("##more", ImGuiDir_Right))
		{
			Direction = 1;
		}
		ImGui::PopItemFlag();
		ImGui::PopID();
		return Direction;
	}
} // namespace

bool DrawWidgetEditPanel(viewmodel::WidgetEditSession& InSession)
{
	bool bChanged{ false };
	ImGui::SetNextWindowPos(ImVec2(16.0f, 70.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(330.0f, 420.0f), ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Widget (ImGui)"))
	{
		ImGui::Text("%s%s", InSession.GetSelectedName().c_str(), InSession.IsDirty() ? " *" : "");
		ImGui::BeginDisabled(!InSession.CanUndo());
		if (ImGui::Button("Undo"))
		{
			InSession.Undo();
			bChanged = true;
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(!InSession.CanRedo());
		if (ImGui::Button("Redo"))
		{
			InSession.Redo();
			bChanged = true;
		}
		ImGui::EndDisabled();
		ImGui::Separator();
		int Id{ 0 };
		for (const viewmodel::EditProperty Property : viewmodel::WidgetEditSession::GetProperties())
		{
			if (!InSession.IsApplicable(Property))
			{
				continue;
			}
			const int Direction{ StepRow(viewmodel::WidgetEditSession::GetPropertyName(Property).c_str(), FormatNumber(InSession.GetValue(Property)), Id++) };
			if (Direction != 0)
			{
				InSession.Nudge(Property, Direction);
				bChanged = true;
			}
		}
		ImGui::Separator();
		for (const viewmodel::EditChoice Choice : viewmodel::WidgetEditSession::GetChoices())
		{
			if (!InSession.IsChoiceApplicable(Choice))
			{
				continue;
			}
			const int Direction{ StepRow(viewmodel::WidgetEditSession::GetChoiceName(Choice).c_str(), InSession.GetChoiceValue(Choice), Id++) };
			if (Direction != 0)
			{
				InSession.CycleChoice(Choice, Direction);
				bChanged = true;
			}
		}
	}
	ImGui::End();
	return bChanged;
}
} // namespace game::view::cocos
#else
namespace game::view::cocos
{
bool DrawWidgetEditPanel(viewmodel::WidgetEditSession&)
{
	return false;
}
} // namespace game::view::cocos
#endif
