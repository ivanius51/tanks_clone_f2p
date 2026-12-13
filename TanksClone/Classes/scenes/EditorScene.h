#pragma once

#include <array>
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include <string>
#include <utility>

#include "cocos2d.h"

#include "model/editor/EditorHistory.h"
#include "model/editor/EditorLayout.h"
#include "model/editor/EditorPalette.h"
#include "model/editor/EditorTools.h"
#include "model/render/MapViewport.h"
#include "scenes/editor/EditorContextMenu.h"
#include "scenes/editor/EditorLibraryPanel.h"
#include "scenes/editor/EditorMapView.h"
#include "scenes/editor/EditorWorkspace.h"
#include "scenes/TypedScene.h"
#include "templates/TUniquePtr.h"
#include "ui/LayoutWidget.h"
#include "ui/Widgets.h"

namespace game
{
struct LevelData;
}

namespace game::model
{
class EditorDocument;
struct EditorCell;
}

namespace game::view::cocos
{
/**
 * The level editor: a left dock (Library, Level), a bottom dock (Palette) and a right dock (History, Script) built from
 * widget files, around a map that scrolls (wheel, middle-button drag, scrollbars, minimap) for any map size. Every dock
 * collapses to a strip with its handle. Map edits go through editor commands, so they can be undone.
 */
class EditorScene : public TypedScene<SceneKind::Editor>
{
public:
	static cocos2d::Scene* CreateScene();

	bool init() override;

	CREATE_FUNC(EditorScene);

	std::size_t GetActiveTab() const { return ActiveTab; }
	std::size_t GetVisibleItemCount() const { return TabEntries.Size(); }
	const model::EditorPalette& GetPalette() const { return Palette; }
	char GetSelectedTile() const;
	const model::EditorDocument& GetDocument() const { return Workspace.GetDocument(); }
	const model::EditorHistory& GetHistory() const { return Workspace.GetHistory(); }
	const LevelData& GetLevelData() const { return Workspace.GetLevel(); }
	model::PaletteLayer GetActiveLayer() const;
	const model::MapViewport& GetViewport() const { return Map.GetViewport(); }
	const model::EditorLayoutResult& GetLayout() const { return Layout; }

	void SelectTab(std::size_t InTab);
	void SelectItem(std::size_t InTabItem);
	void ToggleDock(int InDock);
	void ScrollMap(const model::Vec2f& InDelta);
	model::EditorTool GetTool() const { return Tools.GetTool(); }
	void SetTool(model::EditorTool InTool);
	bool IsMenuOpen() const { return Menu.IsOpen(); }
	void Undo();
	void Redo();
	void JumpToStep(std::size_t InStep);

	void SetAllDocksCollapsed(bool bInCollapsed);
	void SetAutoCollapse(bool bInEnabled);
	bool AreTilesInsideDock() const;
	bool IsEnemyStepperInsideDock() const;
	void ShowMapTab();
	void ShowLibraryTab();
	bool IsLibraryTabShown() const { return LeftTab == LibraryTab && !bRebuildPending; }
	bool AreDockHandlesReachable() const;
	std::size_t CountLibraryLevelsThatFailToOpen(model::LibrarySource InSource);

	cocos2d::Vec2 LayoutToWorld(const model::Vec2f& InPoint) const;
	cocos2d::Vec2 CellToWorld(const model::EditorCell& InCell) const;
	cocos2d::Vec2 GetWorldCentre(const cocos2d::Node* InNode) const;
	LayoutWidget* GetDockHandle(const int InDock) const { return DockHandles[InDock]; }
	LayoutWidget* GetDockTab(int InDock, std::size_t InIndex) const;
	LayoutWidget* GetMenuLine(const model::EditorMenuAction InAction) const { return Menu.GetLine(InAction); }
	LayoutWidget* GetHistoryRow(std::size_t InStep) const;
	LayoutWidget* GetCampaignAddRow(std::size_t InIndex) const { return LibraryPanel.GetAddRow(InIndex); }
	const std::string& GetLibraryGroup() const { return LibraryPanel.GetGroup(); }
	LayoutWidget* GetLibraryRow(const std::size_t InIndex) const { return LibraryPanel.GetLevelRow(InIndex); }
	bool IsDockCollapsed(int InDock) const;
	std::size_t GetRightTab() const { return RightTab; }
	bool HasOpenedLevel() const { return Workspace.HasCurrent(); }
	const model::LibraryEntry& GetOpenedEntry() const { return Workspace.GetCurrent(); }
	const model::CustomLibrary& GetCustomLibrary() const { return Workspace.GetLibrary(); }
	int GetEnemyCount() const;
	float GetTileSize() const;
	float GetZoom() const { return Map.GetZoom(); }
	void SetZoom(float InZoom);
	void FitMap();
	bool IsAutoZoom() const { return Map.IsAutoZoom(); }
	std::size_t GetNewDraftCount() const { return Workspace.GetNewDraftCount(); }
	LayoutWidget* GetEnemyStepperButton(bool bInPlus) const;
	model::Vec2f GetMapScroll() const { return Map.GetViewport().GetScroll(); }

	static constexpr std::size_t LibraryTab = 0;
	static constexpr int LeftDock = 0;
	static constexpr int RightDock = 1;
	static constexpr int BottomDock = 2;

private:
	enum class DragMode
	{
		None,
		Paint,
		HorizontalBar,
		VerticalBar,
		Minimap
	};

	void LoadPalette();
	void BuildDocks();
	LayoutWidget* CreateDock(int InDock, const model::RectF& InRect, bool bInCollapsed, const TArray<std::string>& InTabKeys, std::size_t InActiveTab,
		const TFunction<void(std::size_t), UiCallbackInlineSize>& InOnTab);
	void FillLeftBody(LayoutWidget* InDock);
	void FillBottomBody(LayoutWidget* InDock);
	void FillRightBody(LayoutWidget* InDock);
	void FillHistory(LayoutWidget* InPanel);
	void FillLevelGroup(LayoutWidget* InLevel);
	void FillPaletteOptions(LayoutWidget* InOptions);
	void FillPaletteTile(LayoutWidget* InTile, const model::EditorPaletteEntry& InEntry);
	void BindZoomSlider(LayoutWidget* InRow);
	void BindLayoutStepper(LayoutWidget* InOwner, std::string_view InId, const std::string& InValue, int InKind);
	void ApplyLayout();
	void RebuildLater();
	const model::RectF& GetDockRect(int InDock) const;
	model::RectF GetLocalBox(const cocos2d::Node* InNode) const;

	bool OnTouchBegan(const model::Vec2f& InPoint);
	void OnTouchMoved(const model::Vec2f& InPoint);
	void OnTouchEnded();
	model::Vec2f ToLayoutSpace(const cocos2d::Vec2& InWorldPoint) const;
	void ClickAt(const model::Vec2f& InPoint);
	void ClickPoint(const model::EditorCell& InCell);
	void ClickFloor(const model::EditorCell& InCell);
	void SetFloorCell(const model::EditorCell& InCell, char InFloor);
	void OpenMenu(const model::Vec2f& InPoint);
	void RunMenuAction(model::EditorMenuAction InAction, const model::EditorCell& InCell);

	void Execute(TUniquePtr<model::EditorCommand> InCommand);
	void AfterHistoryChange();
	void ChangeEnemyCount(int InDelta);
	void UpdateEnemyLabel();
	void ChangeTileset(int InStep);
	void ResizeMap(int InColumnsDelta, int InRowsDelta);
	void StepLayoutValue(int InKind, int InStep);
	void JumpToPaletteTile(char InTile);
	bool HasLayerItemAt(const model::EditorCell& InCell) const;
	void RemoveLayerItemAt(const model::EditorCell& InCell);
	char GetSelectedFloor() const;
	std::string GetSelectedPoint() const;
	void SelectLayerEntry(const model::EditorCell& InCell);
	void Test();
	void ShowMessage(const std::string& InText, bool bInGood);

	EditorWorkspace Workspace;
	model::EditorPalette Palette;
	model::EditorToolController Tools;
	model::EditorLayoutResult Layout;
	model::EditorDockState Docks;
	EditorMapView Map{ Workspace.GetDocument(), Palette, Tools, Layout };
	EditorLibraryPanel LibraryPanel{ Workspace };
	EditorContextMenu Menu;

	cocos2d::Node* DocksLayer{ nullptr };
	LayoutWidget* EnemyStepper{ nullptr };
	std::array<LayoutWidget*, 3> DockHandles{};
	std::array<TArray<LayoutWidget*>, 3> DockTabs;
	TArray<LayoutWidget*> HistoryRows;
	TArray<LayoutWidget*> PaletteTiles;
	std::size_t LeftTab{ 0 };
	bool bRebuildPending{ false };
	std::size_t RightTab{ 0 };
	TArray<std::size_t> TabEntries;
	std::size_t ActiveTab{ 0 };
	std::size_t SelectedEntry{ 0 };
	DragMode Drag{ DragMode::None };
	bool bPanning{ false };
	bool bFirstPoint{ false };
	model::Vec2f PanFrom;
};
} // namespace game::view::cocos
