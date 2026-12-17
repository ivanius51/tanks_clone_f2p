#pragma once

#include <map>
#include <memory>
#include <string>

#include "cocos2d.h"

#include "scenes/TypedScene.h"
#include "services/ConfigRefs.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TUniquePtr.h"
#include "ui/imgui/ImGuiHost.h"
#include "viewmodel/MenuEditSession.h"
#include "viewmodel/ViewDef.h"
#include "viewmodel/WidgetEditSession.h"

namespace game::viewmodel
{
struct MenuDef;
}

namespace game::view::cocos
{
class LayoutWidget;

/**
 * The widget editor (debug builds only): lists the views (configs/ui/views: a window, a menu, a dialog), opens one as a whole window (a root widget file with every widget nested in it, filled with sample texts),
 * lists its hierarchy on the left, selects any part (or any menu button) by a click on the picture or on its row, steps its numbers up and
 * down, changes the fields of a menu button, reorders, copies and removes buttons, with undo and redo, and saves every changed file back into the source tree. The numbers and the file text live
 * in viewmodel::WidgetEditSession, one per file; this scene only displays them. Names are shown as written, the tool is
 * not translated.
 */
class WidgetEditorScene : public TypedScene<SceneKind::WidgetEditor>
{
public:
	static cocos2d::Scene* CreateScene();

	bool init() override;
	void onExit() override;
	bool ShowView(const std::string& InId);
	/** Selects a line of the hierarchy, as a click on it does; false when there is no such line. */
	bool SelectTreeLine(int InLine);
	/** Opens or closes the Dear ImGui numbers panel beside the editor (the "ImGui" button). */
	void ToggleImGui();

	CREATE_FUNC(WidgetEditorScene);

private:
	/** One line of the hierarchy: a child (or a file's own numbers) of the file that holds it. */
	struct TreeRow
	{
		std::string File;
		int Index{ viewmodel::WidgetEditSession::WidgetSelected };
		int Depth{ 0 };
		std::string Label;
		TArray<std::string> Chain;
		int MenuItem{ -1 };
	};

	void ShowList();
	/** A small drawing of a view's whole window, for its card in the list. */
	void AddPreview(int InIndex, const cocos2d::Rect& InCard);
	/** Shows a nested widget file on its own; CloseChild returns to where it was opened from. */
	void OpenChild(const std::string& InFile);
	void CloseChild();
	void ShowRoot(const std::string& InFile);
	void OpenView(int InIndex);
	void ApplySamples();
	void ApplyMenu(const viewmodel::MenuDef& InMenu);
	void Rebuild();
	void RebuildNow();
	void BuildPicture();
	/** The largest zoom up to 100% at which the whole picture is seen. */
	void FitZoom();
	void StepZoom(int InDirection);
	cocos2d::Rect GetViewportArea() const;
	void BuildTree();
	void AppendRows(const std::string& InFile, int InDepth, const TArray<std::string>& InChain);
	void BuildSidePanel();
	void BuildMenuItemPanel();
	void OpenPicker(std::string_view InTitle, std::string_view InCurrent, const TArray<std::string>& InChoices, bool bInPreview, const TFunction<void(const std::string&), UiCallbackInlineSize>& InApply);
	TArray<std::string> AllStringKeys() const;
	void ClosePicker();
	void BuildPicker();
	bool PickInPicker(const cocos2d::Vec2& InPoint);
	TArray<std::string> ChoicesFor(viewmodel::MenuField InField) const;
	void BuildTopBar();
	void DrawSelection();
	bool PickAt(const cocos2d::Vec2& InPoint);
	bool PickIn(LayoutWidget* InOwner, const std::string& InFile, const TArray<std::string>& InChain, const cocos2d::Vec2& InPoint, TreeRow& OutRow) const;
	void SelectRow(const TreeRow& InRow);
	LayoutWidget* FindOwner(const TArray<std::string>& InChain) const;
	viewmodel::WidgetEditSession& GetSession(const std::string& InFile);
	viewmodel::WidgetEditSession& GetActive();
	bool IsAnyDirty() const;
	void Save();
	void SetMessage(const std::string& InText);

	TArray<config_refs::GroupEntry> Files;
	TArray<viewmodel::ViewDef> Views;
	int ViewIndex{ -1 };
	int RootIndex{ 0 };
	/** The roots to return to while a nested widget is shown on its own. */
	TArray<int> BackRoots;
	/** The cards of the list, one per view. */
	TArray<cocos2d::Rect> Cards;
	float Zoom{ 1.0f };
	/** The next picture is zoomed to fit. */
	bool bFitZoom{ true };
	/** The section of a tabbed menu being shown. */
	std::string MenuSection;
	int TreeScroll{ 0 };
	std::string ActiveFile;
	TArray<std::string> ActiveChain;
	TMap<FPersistentString, TUniquePtr<viewmodel::WidgetEditSession>> Sessions;
	TMap<FPersistentString, TUniquePtr<viewmodel::MenuEditSession>> MenuSessions;
	viewmodel::MenuEditSession* ActiveMenu{ nullptr };
	TArray<cocos2d::Node*> MenuButtons;
	cocos2d::Node* PickerNode{ nullptr };
	std::string PickerTitle;
	std::string PickerCurrent;
	TFunction<void(const std::string&), UiCallbackInlineSize> PickerApply;
	TArray<std::pair<std::string, std::string>> PickerEntries;
	int PickerScroll{ 0 };
	TArray<TreeRow> Rows;
	cocos2d::ClippingRectangleNode* Viewport{ nullptr };
	LayoutWidget* Picture{ nullptr };
	cocos2d::Node* SidePanel{ nullptr };
	cocos2d::Node* TopBar{ nullptr };
	cocos2d::Node* Tree{ nullptr };
	cocos2d::Node* ListNode{ nullptr };
	cocos2d::DrawNode* Selection{ nullptr };
	cocos2d::Label* Message{ nullptr };
	bool bRebuildQueued{ false };
	/** The Dear ImGui copy of the numbers panel (the "ImGui" button), to compare the two. */
	ImGuiHost ImGuiPanel;
};
} // namespace game::view::cocos
