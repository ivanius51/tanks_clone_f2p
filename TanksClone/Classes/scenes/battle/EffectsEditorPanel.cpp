#include "scenes/battle/EffectsEditorPanel.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "core/BuildInfo.h"
#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/JsonConfigNode.h"
#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "model/editor/EditorLibrary.h"
#include "scenes/MenuScene.h"
#include "scenes/SceneUtils.h"
#include "scenes/battle/BattleCommon.h"
#include "services/DevFiles.h"
#include "services/ConfigRefs.h"
#include "services/UiStyle.h"
#include "ui/LayoutWidget.h"
#include "ui/WidgetFactory.h"
#include "view/cocos/fx/Effects.h"
#include "model/editor/CustomLibrary.h"
#include "model/base/ResourceId.h"
#include "model/editor/JsonNumberSheet.h"

namespace game::view::cocos
{
namespace
{
	constexpr int EffectsPerPage{ 18 };
	constexpr float PanelEdge{ 8.0f };
	const char* const ReplayKey = "effects_editor_replay";

	const model::IConfigNode& Settings()
	{
		return config_refs::GetConfig(ids::configs::EffectEditor);
	}

	bool IsWhole(const model::JsonNumber& InNumber)
	{
		return InNumber.Key == "count" || InNumber.Key == "color" || InNumber.Key == "colors";
	}
}

void EffectsEditorPanel::Open(cocos2d::Node& InHost, cocos2d::Node& InWorld, const cocos2d::Vec2& InSpot)
{
	Host = &InHost;
	World = &InWorld;
	Spot = InSpot;
	// the source file when there is one: it may be newer than the copy the game runs with
	const std::string Source{ GetSourcePath() };
	std::ifstream In(Source.empty() ? cocos2d::FileUtils::getInstance()->fullPathForFilename(std::string(config_refs::ResolveId(ids::configs::Effects).View())) : Source, std::ios::binary);
	Text.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
	Effects = model::json_numbers::GetEntries(Text);
	BuildList();
	BuildNumbers();
	Host->schedule([this](float)
		{ Play(); }, Settings().GetValueOr("interval_seconds", 1.2f), ReplayKey);
}

bool EffectsEditorPanel::Select(const std::string& InEffect)
{
	for (int Index = 0; Index < static_cast<int>(Effects.Size()); ++Index)
	{
		if (Effects[Index] == InEffect)
		{
			Selected = Index;
			Page = Index / EffectsPerPage;
			Section.clear();
			BuildList();
			BuildNumbers();
			// on the next frame: the particle and shockwave layers exist only once the scene is running
			Host->scheduleOnce([this](float)
				{ Play(); }, 0.1f, "effects_editor_first");
			return true;
		}
	}
	return false;
}

void EffectsEditorPanel::BuildList()
{
	if (List)
	{
		List->removeFromParent();
	}
	List = WidgetFactory::Create("effect_list");
	const int Count{ static_cast<int>(Effects.Size()) };
	const int Pages{ std::max(1, (Count + EffectsPerPage - 1) / EffectsPerPage) };
	List->SetText("title", "Effects " + std::to_string(Page + 1) + " / " + std::to_string(Pages));
	const int First{ Page * EffectsPerPage };
	const int Shown{ std::clamp(Count - First, 0, EffectsPerPage) };
	const TArray<LayoutWidget*> Items{ List->SetListCount("effects", static_cast<std::size_t>(Shown)) };
	for (int Row = 0; Row < Shown; ++Row)
	{
		const int Index{ First + Row };
		Items[Row]->SetText("text", std::string(Index == Selected ? "> " : "") + Effects[Index]);
		// picked on the next frame: the list rebuilds, and the clicked button with it
		Items[Row]->SetClickHandler([this, Index]()
			{ Host->scheduleOnce([this, Index](float)
				  { Select(Effects[Index]); }, 0.0f, "effects_editor_pick"); });
	}
	const TArray<LayoutWidget*> Actions{ List->SetListCount("actions", 4) };
	Actions[0]->SetText("text", "Next page");
	Actions[0]->SetClickHandler([this, Pages]()
		{ Host->scheduleOnce([this, Pages](float)
			  { Page = (Page + 1) % Pages; BuildList(); }, 0.0f, "effects_editor_page"); });
	Actions[1]->SetText("text", "Replay");
	Actions[1]->SetClickHandler([this]()
		{ Play(); });
	Actions[2]->SetText("text", "Save to config");
	Actions[2]->SetClickHandler([this]()
		{ Save(); });
	Actions[3]->SetText("text", "Back");
	Actions[3]->SetClickHandler([]()
		{ SwitchScene(MenuScene::CreateScene()); });

	const cocos2d::Vec2 Origin{ cocos2d::Director::getInstance()->getVisibleOrigin() };
	const cocos2d::Size Visible{ cocos2d::Director::getInstance()->getVisibleSize() };
	List->setPosition(Origin.x + PanelEdge + List->getContentSize().width / 2, Origin.y + Visible.height - PanelEdge - List->getContentSize().height / 2);
	Host->addChild(List, ZHud + 2);
}

void EffectsEditorPanel::BuildNumbers()
{
	if (Numbers)
	{
		Numbers->removeFromParent();
		Numbers = nullptr;
	}
	if (Effects.IsEmpty())
	{
		return;
	}
	const TArray<model::JsonNumber> All{ model::json_numbers::Find(Text, Effects[Selected]) };
	TArray<std::string> Sections;
	Maxima.Clear();
	for (const model::JsonNumber& Number : All)
	{
		if (std::find(Sections.begin(), Sections.end(), Number.Section) == Sections.end())
		{
			Sections.PushBack(Number.Section);
		}
		Maxima.PushBack(GetMax(Number));
	}
	if (!Sections.IsEmpty() && std::find(Sections.begin(), Sections.end(), Section) == Sections.end())
	{
		Section = Sections.Front();
	}

	Numbers = WidgetFactory::Create("effect_numbers");
	Numbers->SetText("title", Effects[Selected]);
	const TArray<LayoutWidget*> Tabs{ Numbers->SetListCount("sections", Sections.Size()) };
	for (std::size_t Index = 0; Index < Sections.Size(); ++Index)
	{
		const std::string Name{ Sections[Index] };
		Tabs[Index]->SetText("text", std::string(Name == Section ? "> " : "") + (Name.empty() ? "frames" : Name));
		Tabs[Index]->SetClickHandler([this, Name]()
			{ Host->scheduleOnce([this, Name](float)
				  { Section = Name; BuildNumbers(); }, 0.0f, "effects_editor_section"); });
	}
	RowNumbers.Clear();
	for (std::size_t Index = 0; Index < All.Size(); ++Index)
	{
		if (All[Index].Section == Section)
		{
			RowNumbers.PushBack(static_cast<int>(Index));
		}
	}
	Rows = Numbers->SetListCount("rows", RowNumbers.Size());
	for (int Row = 0; Row < static_cast<int>(RowNumbers.Size()); ++Row)
	{
		const int Index{ RowNumbers[Row] };
		const model::JsonNumber& Number{ All[Index] };
		Rows[Row]->SetText("caption", Number.Path);
		Rows[Row]->SetText("value", cocos2d::StringUtils::format("%g", Number.Value));
		LayoutWidget* const Slider = Rows[Row]->FindWidget("slider");
		Slider->SetSliderRange(0.0f, Maxima[Index], Rows[Row]->GetDef().SliderStep);
		Slider->SetSliderValue(Number.Value / Maxima[Index]);
		Slider->SetSliderHandler([this, Row](const float InFraction)
			{ SetNumber(Row, InFraction); });
	}

	const cocos2d::Vec2 Origin{ cocos2d::Director::getInstance()->getVisibleOrigin() };
	const cocos2d::Size Visible{ cocos2d::Director::getInstance()->getVisibleSize() };
	Numbers->setPosition(Origin.x + Visible.width - PanelEdge - Numbers->getContentSize().width / 2, Origin.y + Visible.height - PanelEdge - Numbers->getContentSize().height / 2);
	Host->addChild(Numbers, ZHud + 2);
}

void EffectsEditorPanel::SetNumber(const int InRow, const float InFraction)
{
	const TArray<model::JsonNumber> All{ model::json_numbers::Find(Text, Effects[Selected]) };
	const int Index{ RowNumbers[InRow] };
	model::json_numbers::Replace(Text, All[Index], InFraction * Maxima[Index], IsWhole(All[Index]));
	Rows[InRow]->SetText("value", cocos2d::StringUtils::format("%g", model::json_numbers::Find(Text, Effects[Selected])[Index].Value));
}

void EffectsEditorPanel::Play()
{
	if (Effects.IsEmpty())
	{
		return;
	}
	const TJsonConfigNodeHandle Root{ JsonConfigNode::Parse(Text, "effects editor") };
	if (const model::IConfigNode* const Definition = Root ? Root->FindChild(Effects[Selected]) : nullptr)
	{
		effects::PlayDefinition(*Definition, *World, Spot, cocos2d::Vec2(0.0f, 1.0f));
	}
}

void EffectsEditorPanel::Save()
{
	const bool bSaved{ !GetSourcePath().empty()
					   && dev_files::Write(GameContext::Get<UiStyle>().GetEditor().DevResourcesRoot, config_refs::ResolveId(ids::configs::Effects).View(), Text) };
	List->SetText("title", bSaved ? "Saved" : "Not saved (no source folder)");
}

float EffectsEditorPanel::GetMax(const model::JsonNumber& InNumber) const
{
	const model::IConfigNode* const Limits = Settings().FindChild("max");
	const float Fallback{ Settings().GetValueOr("default_max", 10.0f) };
	const float Limit{ Limits ? Limits->GetValueOr(InNumber.Key, Fallback) : Fallback };
	// a number already above the limit keeps room to move
	return std::max(Limit, InNumber.Value * 1.5f);
}

std::string EffectsEditorPanel::GetSourcePath() const
{
	const std::string Root{ GameContext::Get<UiStyle>().GetEditor().DevResourcesRoot };
	if (!bHasDebugTools || Root.empty() || !std::filesystem::is_directory(Root))
	{
		return std::string();
	}
	return model::JoinSourcePath(Root, config_refs::ResolveId(ids::configs::Effects).View());
}
} // namespace game::view::cocos
