#include "scenes/editor/EditorLibraryPanel.h"

#include <algorithm>
#include <array>
#include <utility>

#include "core/ResourceIds.h"
#include "scenes/editor/EditorCommon.h"

namespace game::view::cocos
{
namespace
{
	constexpr std::string_view GroupMain{ "main" };
	constexpr std::string_view GroupTest{ "test" };
}

void EditorLibraryPanel::Fill(LayoutWidget* const InBody, const float InWidth)
{
	LayoutWidget* const Panel = LayoutWidget::Create(ids::widgets::EditorLibrary);
	if (!Panel)
	{
		return;
	}
	Panel->SetFixedSize(cocos2d::Size(InWidth, 0.0f));
	if (IsGroupEditable() && !Workspace.GetLibrary().FindCampaign(Group))
	{
		Group = std::string(model::CustomLibrary::DefaultCampaignId);
	}
	const auto SelectGroup = [this](const std::string& InGroup)
	{
		Group = InGroup;
		Page = 0;
		CampaignLevel = 0;
		Rebuild();
	};

	LayoutWidget* const Sources = Panel->FindWidget("sources");
	const std::array<std::pair<std::string_view, std::string>, 3> Groups{ { { "first", std::string(GroupMain) },
		{ "second", std::string(model::CustomLibrary::DefaultCampaignId) }, { "third", std::string(GroupTest) } } };
	for (const auto& [ButtonId, Source] : Groups)
	{
		LayoutWidget* const SourceButton = Sources->FindWidget(ButtonId);
		SourceButton->SetEnabled(Group != Source);
		SourceButton->SetClickHandler([SelectGroup, Source]()
			{ SelectGroup(Source); });
	}

	TArray<const model::CampaignDef*> Campaigns;
	for (const model::CampaignDef& Campaign : Workspace.GetLibrary().GetCampaigns())
	{
		if (Campaign.Id != model::CustomLibrary::DefaultCampaignId)
		{
			Campaigns.PushBack(&Campaign);
		}
	}
	const TArray<LayoutWidget*> CampaignRows{ Panel->SetListCount("campaigns", Campaigns.Size()) };
	for (std::size_t Index = 0; Index < CampaignRows.Size(); ++Index)
	{
		const std::string Id{ Campaigns[Index]->Id.ToString() };
		editor::SetRow(CampaignRows[Index], Campaigns[Index]->Name.ToString(), std::to_string(Campaigns[Index]->LevelIds.Size()), Id == Group, [SelectGroup, Id]()
			{ SelectGroup(Id); });
	}
	Panel->BindClick("campaign_new", [this]()
		{ ChangeCampaign([this](model::CustomLibrary& InLibrary)
			  {
			Group = InLibrary.AddCampaign(editor::Text("EDITOR_CAMP_NAME") + " " + std::to_string(InLibrary.GetCampaigns().Size()));
			Page = 0;
			CampaignLevel = 0; }); });

	const bool bEditable{ IsGroupEditable() };
	const bool bIsCustomHome{ Group == model::CustomLibrary::DefaultCampaignId };
	const TArray<model::LibraryEntry> Shown{ bEditable ? model::BuildCampaignEntries(*Workspace.GetLibrary().FindCampaign(Group))
													   : model::FilterLibraryEntries(Workspace.GetLibraryEntries(), GetLibrarySource()) };
	const std::size_t Rows{ static_cast<std::size_t>(std::max(1, editor::Style().LibraryRows)) };
	const std::size_t Pages{ std::max<std::size_t>(1, (Shown.Size() + Rows - 1) / Rows) };
	Page = std::min(Page, Pages - 1);
	Panel->SetFlag("add_levels", false);
	Panel->SetFlag("empty", Shown.IsEmpty());
	Panel->SetFlag("paged", Pages > 1);
	Panel->SetFlag("campaign_levels", bEditable);
	Panel->SetFlag("campaign_custom", bEditable && !bIsCustomHome);

	TArray<std::string> Unsaved;
	if (bIsCustomHome)
	{
		Unsaved = Workspace.GetNewDraftKeys();
		if (!Workspace.HasCurrent() && Workspace.GetHistory().GetSize() > 0)
		{
			Unsaved.PushBack(Workspace.GetNewKey());
		}
	}
	const std::size_t FirstShown{ Page * Rows };
	const std::size_t ShownCount{ std::min(Shown.Size(), (Page + 1) * Rows) - FirstShown };
	LevelRows = Panel->SetListCount("levels", ShownCount + Unsaved.Size());
	for (std::size_t Row = 0; Row < ShownCount; ++Row)
	{
		const std::size_t Index{ FirstShown + Row };
		const model::LibraryEntry Entry{ Shown[Index] };
		const bool bIsCurrent{ Workspace.HasCurrent() && Workspace.GetCurrent().Source == Entry.Source && Workspace.GetCurrent().Id == Entry.Id };
		const bool bIsMarked{ bEditable && Index == CampaignLevel };
		const bool bIsEdited{ Workspace.HasDraft(Entry) || (bIsCurrent && Workspace.GetHistory().GetSize() > 0) };
		editor::SetRow(LevelRows[Row], (bEditable ? std::to_string(Index + 1) + ". " : std::string()) + Entry.Title, bIsMarked ? "*" : bIsEdited ? "~"
																																				 : std::string(),
			bIsCurrent,
			[this, Entry, Index]()
			{ CampaignLevel = Index; Workspace.OpenEntry(Entry); Rebuild(); });
	}
	for (std::size_t Row = 0; Row < Unsaved.Size(); ++Row)
	{
		const std::string Key{ Unsaved[Row] };
		editor::SetRow(LevelRows[ShownCount + Row], editor::Text("EDITOR_NEW_DRAFT") + " " + Key.substr(Key.find(':') + 1), "~", Key == Workspace.GetNewKey() && !Workspace.HasCurrent(),
			[this, Key]()
			{ Workspace.OpenNewDraft(Key); Rebuild(); });
	}
	LayoutWidget* const Pager = Panel->FindWidget("pager");
	Pager->FindWidget("first")->SetEnabled(Page > 0);
	Pager->BindClick("first", [this]()
		{ --Page; Rebuild(); });
	Pager->FindWidget("second")->SetEnabled(Page + 1 < Pages);
	Pager->BindClick("second", [this]()
		{ ++Page; Rebuild(); });

	AddRows.Clear();
	if (bEditable)
	{
		FillCampaignTools(Panel);
	}
	Panel->BindClick("level_new", [this]()
		{ Workspace.NewLevel(); Rebuild(); });
	Panel->Relayout();
	InBody->AppendNode(Panel);
}

void EditorLibraryPanel::FillCampaignTools(LayoutWidget* const InPanel)
{
	const std::string Id{ Group };
	const TArray<FPersistentString> Levels{ Workspace.GetLibrary().FindCampaign(Id)->LevelIds };
	const bool bIsCustomHome{ Id == model::CustomLibrary::DefaultCampaignId };
	const std::size_t Marked{ std::min(CampaignLevel, Levels.IsEmpty() ? std::size_t(0) : Levels.Size() - 1) };
	const auto Reorder = [this, Id, Levels, Marked](const int InStep)
	{
		TArray<FPersistentString> Order = Levels;
		const std::size_t Target{ static_cast<std::size_t>(static_cast<int>(Marked) + InStep) };
		std::swap(Order[Marked], Order[Target]);
		CampaignLevel = Target;
		ChangeCampaign([Id, Order](model::CustomLibrary& InLibrary)
			{ InLibrary.SetCampaignLevels(Id, Order); });
	};
	LayoutWidget* const Moves = InPanel->FindWidget("moves");
	Moves->SetPartVisible("third", !bIsCustomHome);
	Moves->FindWidget("first")->SetEnabled(!Levels.IsEmpty() && Marked > 0);
	Moves->BindClick("first", [Reorder]()
		{ Reorder(-1); });
	Moves->FindWidget("second")->SetEnabled(!Levels.IsEmpty() && Marked + 1 < Levels.Size());
	Moves->BindClick("second", [Reorder]()
		{ Reorder(1); });
	Moves->FindWidget("third")->SetEnabled(!Levels.IsEmpty());
	Moves->BindClick("third", [this, Levels, Marked]()
		{
		const FPersistentString LevelId{ Levels[Marked] };
		ChangeCampaign([LevelId](model::CustomLibrary& InLibrary) { InLibrary.AssignLevel(LevelId.ToString(), model::CustomLibrary::DefaultCampaignId); }); });
	if (bIsCustomHome)
	{
		return;
	}

	const model::CampaignDef* const Home = Workspace.GetLibrary().FindCampaign(model::CustomLibrary::DefaultCampaignId);
	const TArray<FPersistentString> HomeLevels{ Home ? Home->LevelIds : TArray<FPersistentString>() };
	InPanel->SetFlag("add_levels", !HomeLevels.IsEmpty());
	const std::size_t Rows{ static_cast<std::size_t>(std::max(1, editor::Style().LibraryRows)) };
	AddRows = InPanel->SetListCount("add_rows", std::min(HomeLevels.Size(), Rows));
	for (std::size_t Index = 0; Index < AddRows.Size(); ++Index)
	{
		const FPersistentString LevelId{ HomeLevels[Index] };
		editor::SetRow(AddRows[Index], LevelId.ToString(), "+", false, [this, Id, LevelId]()
			{
			CampaignLevel = 0;
			ChangeCampaign([Id, LevelId](model::CustomLibrary& InLibrary) { InLibrary.AssignLevel(LevelId.ToString(), Id); }); });
	}
	const FPersistentString CampaignId(Id);
	InPanel->BindClick("campaign_delete", [this, CampaignId]()
		{ ChangeCampaign([this, CampaignId](model::CustomLibrary& InLibrary)
			  {
			const TArray<FPersistentString> Orphans{ InLibrary.FindCampaign(CampaignId.View())->LevelIds };
			for (const FPersistentString& LevelId : Orphans)
			{
				InLibrary.AssignLevel(LevelId.View(), model::CustomLibrary::DefaultCampaignId);
			}
			InLibrary.RemoveCampaign(CampaignId.View());
			Group = std::string(model::CustomLibrary::DefaultCampaignId); }); });
}

void EditorLibraryPanel::ChangeCampaign(const TFunction<void(model::CustomLibrary&), UiCallbackInlineSize>& InChange)
{
	InChange(Workspace.GetLibrary());
	Workspace.GetLibrary().Save(GameContext::Get().GetStorage());
	Rebuild();
}

bool EditorLibraryPanel::IsGroupEditable() const
{
	return Group != GroupMain && Group != GroupTest;
}

model::LibrarySource EditorLibraryPanel::GetLibrarySource() const
{
	return Group == GroupMain ? model::LibrarySource::Campaign : Group == GroupTest ? model::LibrarySource::Test
																					: model::LibrarySource::Custom;
}

std::string EditorLibraryPanel::GetSaveCampaign() const
{
	return IsGroupEditable() ? Group : std::string(model::CustomLibrary::DefaultCampaignId);
}

void EditorLibraryPanel::ClearRows()
{
	LevelRows.Clear();
	AddRows.Clear();
}
} // namespace game::view::cocos
