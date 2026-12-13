#pragma once

#include <string>

#include "scenes/editor/EditorWorkspace.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "ui/LayoutWidget.h"
#include "ui/Widgets.h"

namespace game::view::cocos
{
/** The Library tab of the editor's left dock: level sources and campaigns, their levels, and campaign editing. */
class EditorLibraryPanel
{
public:
	explicit EditorLibraryPanel(EditorWorkspace& InWorkspace)
		: Workspace(InWorkspace)
	{
	}

	/** Asks the editor to build its docks again, on the next frame. */
	void SetRebuild(TFunction<void()> InRebuild) { Rebuild = std::move(InRebuild); }
	void Fill(LayoutWidget* InBody, float InWidth);
	/** Forgets the row widgets before the docks are thrown away. */
	void ClearRows();

	const std::string& GetGroup() const { return Group; }
	/** The campaign that takes a newly saved level. */
	std::string GetSaveCampaign() const;
	LayoutWidget* GetLevelRow(const std::size_t InIndex) const { return InIndex < LevelRows.Size() ? LevelRows[InIndex] : nullptr; }
	LayoutWidget* GetAddRow(const std::size_t InIndex) const { return InIndex < AddRows.Size() ? AddRows[InIndex] : nullptr; }

private:
	void FillCampaignTools(LayoutWidget* InPanel);
	void ChangeCampaign(const TFunction<void(model::CustomLibrary&), UiCallbackInlineSize>& InChange);
	bool IsGroupEditable() const;
	model::LibrarySource GetLibrarySource() const;

	EditorWorkspace& Workspace;
	TFunction<void()> Rebuild;
	std::string Group{ "main" };
	std::size_t Page{ 0 };
	std::size_t CampaignLevel{ 0 };
	TArray<LayoutWidget*> LevelRows;
	TArray<LayoutWidget*> AddRows;
};
} // namespace game::view::cocos
