#include "scenes/EditorScene.h"
#include "model/base/Log.h"
#include "templates/TFunction.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

#include "ui/ActionListener.h"
#include "ui/CocosConvert.h"

#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/level/EnemyCatalog.h"
#include "game/ResourceManifest.h"
#include "scenes/editor/EditorCommon.h"
#include "scenes/GameScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SceneUtils.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"
#include "services/ResourceManager.h"
#include "services/StringsManager.h"
#include "services/UiStyle.h"
#include "ui/Background.h"
#include "ui/WidgetFactory.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
// getLocation() flips Y again; the desktop view already sends GL coordinates.
cocos2d::Vec2 MouseWorld(const cocos2d::EventMouse& InEvent)
{
	return cocos2d::Vec2(InEvent.getCursorX(), InEvent.getCursorY());
}

namespace
{
	constexpr int ZDocks{ 5 };
	constexpr int ZMessage{ 20 };
	constexpr std::size_t MaxHistoryRows{ 9 };
	constexpr std::size_t MapTab{ 1 };
	constexpr float FutureRowOpacity{ 0.45f };
	constexpr std::string_view DockStripId{ "dock_strip" };

	model::RectF GetScreenBounds()
	{
		return GetScreenLayout().GetVisibleRect();
	}

	void SetStepper(LayoutWidget* const InOwner, const std::string_view InId, const std::string& InValue, const LayoutWidget::ClickAction& InPrevious, const LayoutWidget::ClickAction& InNext)
	{
		LayoutWidget* const Stepper = InOwner->FindWidget(InId);
		Stepper->SetText("value", InValue);
		Stepper->BindClick("prev", InPrevious);
		Stepper->BindClick("next", InNext);
	}
}

cocos2d::Scene* EditorScene::CreateScene()
{
	return EditorScene::create();
}

bool EditorScene::init()
{
	if (!Scene::init())
	{
		return false;
	}

	LoadPalette();
	Workspace.SetHandlers([this](const bool bInOtherLevel)
		{
		if (bInOtherLevel)
		{
			Tools.ClearSelection();
		}
		ApplyLayout(); },
		[this](const std::string& InText, const bool bInGood)
		{ ShowMessage(InText, bInGood); });
	Workspace.Load();
	Map.SetSelectedPoint([this]()
		{ return GetSelectedPoint(); });
	LibraryPanel.SetRebuild([this]()
		{ RebuildLater(); });

	addChild(widgets::CreateScreenBackground(), -1);
	Map.Attach(this);
	DocksLayer = cocos2d::Node::create();
	addChild(DocksLayer, ZDocks);
	SelectTab(0);
	BuildDocks();
	ApplyLayout();
	OnScreenLayoutChanged(this, [this](const model::ScreenLayout&)
		{ RebuildLater(); });
	Menu.Attach(this);
	Map.GetViewport().CenterOn(model::Vec2f(Map.GetViewport().GetContentSize().X / 2, Map.GetViewport().GetContentSize().Y / 2));
	Map.ApplyScroll();

	auto CurrentTouch{ cocos2d::EventListenerTouchOneByOne::create() };
	CurrentTouch->setSwallowTouches(true);
	CurrentTouch->onTouchBegan = [this](cocos2d::Touch* const InTouch, cocos2d::Event*)
	{ return OnTouchBegan(ToLayoutSpace(InTouch->getLocation())); };
	CurrentTouch->onTouchMoved = [this](cocos2d::Touch* const InTouch, cocos2d::Event*)
	{ OnTouchMoved(ToLayoutSpace(InTouch->getLocation())); };
	CurrentTouch->onTouchEnded = [this](cocos2d::Touch*, cocos2d::Event*)
	{ OnTouchEnded(); };
	CurrentTouch->onTouchCancelled = [this](cocos2d::Touch*, cocos2d::Event*)
	{ OnTouchEnded(); };
	_eventDispatcher->addEventListenerWithSceneGraphPriority(CurrentTouch, Map.GetClipNode());

	auto CurrentMouse{ cocos2d::EventListenerMouse::create() };
	CurrentMouse->onMouseScroll = [this](cocos2d::Event* const InEvent)
	{
		const auto Mouse{ static_cast<cocos2d::EventMouse*>(InEvent) };
		if (!Layout.MapView.Contains(ToLayoutSpace(MouseWorld(*Mouse))))
		{
			return;
		}
		ScrollMap(model::Vec2f(Mouse->getScrollX() * Map.GetTileSize(), -Mouse->getScrollY() * Map.GetTileSize()));
	};
	CurrentMouse->onMouseDown = [this](cocos2d::Event* const InEvent)
	{
		const auto Mouse{ static_cast<cocos2d::EventMouse*>(InEvent) };
		if (Mouse->getMouseButton() == cocos2d::EventMouse::MouseButton::BUTTON_RIGHT && Layout.MapView.Contains(ToLayoutSpace(MouseWorld(*Mouse))))
		{
			OpenMenu(ToLayoutSpace(MouseWorld(*Mouse)));
		}
		else if (Mouse->getMouseButton() == cocos2d::EventMouse::MouseButton::BUTTON_MIDDLE && Layout.MapView.Contains(ToLayoutSpace(MouseWorld(*Mouse))))
		{
			bPanning = true;
			PanFrom = ToLayoutSpace(MouseWorld(*Mouse));
		}
	};
	CurrentMouse->onMouseMove = [this](cocos2d::Event* const InEvent)
	{
		if (!bPanning)
		{
			return;
		}
		const model::Vec2f Now{ ToLayoutSpace(MouseWorld(*static_cast<cocos2d::EventMouse*>(InEvent))) };
		ScrollMap(PanFrom - Now);
		PanFrom = Now;
	};
	CurrentMouse->onMouseUp = [this](cocos2d::Event* const InEvent)
	{
		if (static_cast<cocos2d::EventMouse*>(InEvent)->getMouseButton() == cocos2d::EventMouse::MouseButton::BUTTON_MIDDLE)
		{
			bPanning = false;
		}
	};
	_eventDispatcher->addEventListenerWithSceneGraphPriority(CurrentMouse, this);

	AddActionHandler(this, [this](const model::InputAction InAction)
		{
		if (InAction >= model::InputAction::SelectItem1 && InAction <= model::InputAction::SelectItem9)
		{
			SelectItem(static_cast<std::size_t>(InAction) - static_cast<std::size_t>(model::InputAction::SelectItem1));
		}
		else if (InAction == model::InputAction::NextTab && !Palette.GetTabs().IsEmpty())
		{
			SelectTab((ActiveTab + 1) % Palette.GetTabs().Size());
		}
		else if (InAction == model::InputAction::Back)
		{
			SwitchScene(MenuScene::CreateScene());
		} }, model::InputContext::Editor);
	return true;
}

void EditorScene::LoadPalette()
{
	const ConfigReader& Reader{ GameContext::Get<ConfigReader>() };
	ResourceManager& Resources{ GameContext::Get<ResourceManager>() };
	const auto FindConfig = [&Reader, &Resources](const std::string& InId) -> const model::IConfigNode*
	{
		const FPersistentString Path = Resources.ResolvePath(model::ResourceId(InId), model::ResourceKind::Config);
		return Reader.HasConfig(Path) ? &Reader.GetConfig(Path) : nullptr;
	};
	if (!Palette.FromConfig(Reader.GetConfig(config_refs::ResolveId(ids::configs::EditorPalette)), GameContext::Get<LevelLegendManager>().Get(), FindConfig))
	{
		model::Log::Info("Editor palette is empty");
	}
	for (const std::string& Error : Palette.GetErrors())
	{
		model::Log::Info("Editor palette: %s", Error.c_str());
	}
}

model::PaletteLayer EditorScene::GetActiveLayer() const
{
	return ActiveTab < Palette.GetTabs().Size() ? Palette.GetTabs()[ActiveTab].Layer : model::PaletteLayer::Ground;
}

char EditorScene::GetSelectedFloor() const
{
	const auto& Entries{ Palette.GetEntries() };
	const bool bFloor{ GetActiveLayer() == model::PaletteLayer::Floor && SelectedEntry < Entries.Size() };
	return bFloor ? Entries[SelectedEntry].Tile : tiles::Empty;
}

std::string EditorScene::GetSelectedPoint() const
{
	const auto& Entries{ Palette.GetEntries() };
	const bool bPoint{ GetActiveLayer() == model::PaletteLayer::Points && SelectedEntry < Entries.Size() && Entries[SelectedEntry].Icon == model::PaletteIcon::Point };
	return bPoint ? Entries[SelectedEntry].NameKey : std::string();
}

bool EditorScene::HasLayerItemAt(const model::EditorCell& InCell) const
{
	switch (GetActiveLayer())
	{
	case model::PaletteLayer::Floor:
		return Workspace.GetDocument().GetFloorTile(InCell) != tiles::Empty;
	case model::PaletteLayer::Points:
		return Workspace.GetDocument().GetLayers().FindPointAt(InCell.Column, InCell.Row) != nullptr;
	case model::PaletteLayer::Ground:
		break;
	}
	return Workspace.GetDocument().GetTile(InCell) != tiles::Empty;
}

void EditorScene::RemoveLayerItemAt(const model::EditorCell& InCell)
{
	switch (GetActiveLayer())
	{
	case model::PaletteLayer::Floor:
		SetFloorCell(InCell, tiles::Empty);
		break;
	case model::PaletteLayer::Points:
		Execute(MakeUnique<model::SetPointCommand>(InCell, std::string()));
		break;
	case model::PaletteLayer::Ground:
		Execute(MakeUnique<model::RemoveTileCommand>(InCell));
		break;
	}
}

void EditorScene::SelectLayerEntry(const model::EditorCell& InCell)
{
	const auto& Entries{ Palette.GetEntries() };
	const model::LevelPoint* const Point = Workspace.GetDocument().GetLayers().FindPointAt(InCell.Column, InCell.Row);
	const bool bPoints{ GetActiveLayer() == model::PaletteLayer::Points };
	const char Floor{ Workspace.GetDocument().GetFloorTile(InCell) };
	for (std::size_t Index = 0; Index < Entries.Size(); ++Index)
	{
		const bool bMatch{ bPoints ? Point && Entries[Index].Icon == model::PaletteIcon::Point && Entries[Index].NameKey == Point->Name
								   : Entries[Index].Icon == model::PaletteIcon::Swatch && Entries[Index].Tile == Floor };
		if (bMatch)
		{
			SelectItem(static_cast<std::size_t>(std::find(TabEntries.begin(), TabEntries.end(), Index) - TabEntries.begin()));
			return;
		}
	}
}

char EditorScene::GetSelectedTile() const
{
	const auto& Entries{ Palette.GetEntries() };
	return SelectedEntry < Entries.Size() ? Entries[SelectedEntry].Tile : tiles::Empty;
}

model::Vec2f EditorScene::ToLayoutSpace(const cocos2d::Vec2& InWorldPoint) const
{
	return FromCocos(convertToNodeSpace(InWorldPoint));
}

cocos2d::Vec2 EditorScene::LayoutToWorld(const model::Vec2f& InPoint) const
{
	return convertToWorldSpace(ToCocos(InPoint));
}

cocos2d::Vec2 EditorScene::GetWorldCentre(const cocos2d::Node* const InNode) const
{
	return InNode->getParent()->convertToWorldSpace(InNode->getPosition());
}

cocos2d::Vec2 EditorScene::CellToWorld(const model::EditorCell& InCell) const
{
	const model::Vec2f InView{ Map.GetViewport().ContentToView(Map.GetViewport().CellCenter(InCell, Map.GetTileSize())) };
	return LayoutToWorld(InView + Layout.MapView.Origin);
}

LayoutWidget* EditorScene::GetDockTab(const int InDock, const std::size_t InIndex) const
{
	return InIndex < DockTabs[InDock].Size() ? DockTabs[InDock][InIndex] : nullptr;
}

LayoutWidget* EditorScene::GetHistoryRow(const std::size_t InStep) const
{
	const std::size_t Visible{ HistoryRows.Size() };
	const std::size_t First{ Workspace.GetHistory().GetStep() + 1 > Visible ? Workspace.GetHistory().GetStep() + 1 - Visible : 0 };
	return InStep >= First && InStep - First < Visible ? HistoryRows[InStep - First] : nullptr;
}

bool EditorScene::IsDockCollapsed(const int InDock) const
{
	return InDock == LeftDock ? Layout.bLeftCollapsed : InDock == RightDock ? Layout.bRightCollapsed
																			: Layout.bBottomCollapsed;
}

LayoutWidget* EditorScene::GetEnemyStepperButton(const bool bInPlus) const
{
	return EnemyStepper ? EnemyStepper->FindWidget(bInPlus ? "next" : "prev") : nullptr;
}

int EditorScene::GetEnemyCount() const
{
	return std::atoi(Workspace.GetDocument().GetProperty(std::string(editor::ShowEnemiesKey)).c_str());
}

const model::RectF& EditorScene::GetDockRect(const int InDock) const
{
	return InDock == LeftDock ? Layout.LeftDock : InDock == RightDock ? Layout.RightDock
																	  : Layout.BottomDock;
}

model::RectF EditorScene::GetLocalBox(const cocos2d::Node* const InNode) const
{
	const cocos2d::Vec2 Centre{ DocksLayer->convertToNodeSpace(InNode->getParent()->convertToWorldSpace(InNode->getPosition())) };
	const cocos2d::Size Size{ InNode->getContentSize() };
	return model::RectF(model::Vec2f(Centre.x - Size.width / 2, Centre.y - Size.height / 2), model::Vec2f(Size.width, Size.height));
}

void EditorScene::SetAutoCollapse(const bool bInEnabled)
{
	Docks.bAutoCollapse = bInEnabled;
	BuildDocks();
}

void EditorScene::SetAllDocksCollapsed(const bool bInCollapsed)
{
	Docks.bLeftCollapsed = Docks.bRightCollapsed = Docks.bBottomCollapsed = bInCollapsed;
	BuildDocks();
}

bool EditorScene::AreTilesInsideDock() const
{
	if (PaletteTiles.IsEmpty())
	{
		return false;
	}
	for (const LayoutWidget* const Tile : PaletteTiles)
	{
		const model::RectF Box{ GetLocalBox(Tile) };
		if (!Layout.BottomDock.Contains(Box.Origin) || !Layout.BottomDock.Contains(Box.Origin + Box.Size))
		{
			return false;
		}
	}
	return true;
}

void EditorScene::ShowMapTab()
{
	LeftTab = MapTab;
	RebuildLater();
}

void EditorScene::ShowLibraryTab()
{
	LeftTab = LibraryTab;
	RebuildLater();
}

bool EditorScene::IsEnemyStepperInsideDock() const
{
	if (!EnemyStepper)
	{
		return false;
	}
	const model::RectF Box{ GetLocalBox(EnemyStepper) };
	return Layout.LeftDock.Contains(Box.Origin) && Layout.LeftDock.Contains(Box.Origin + Box.Size);
}

bool EditorScene::AreDockHandlesReachable() const
{
	for (int Dock = 0; Dock < static_cast<int>(DockHandles.size()); ++Dock)
	{
		const LayoutWidget* const Handle = DockHandles[Dock];
		if (!Handle || !Handle->isVisible())
		{
			return false;
		}
		const model::RectF Box{ GetLocalBox(Handle) };
		if (!GetDockRect(Dock).Contains(Box.Origin) || !GetDockRect(Dock).Contains(Box.Origin + Box.Size))
		{
			return false;
		}
	}
	return true;
}

void EditorScene::ToggleDock(const int InDock)
{
	bool& bCollapsed{ InDock == LeftDock ? Docks.bLeftCollapsed : InDock == RightDock ? Docks.bRightCollapsed
																					  : Docks.bBottomCollapsed };
	const bool bShownCollapsed{ InDock == LeftDock ? Layout.bLeftCollapsed : InDock == RightDock ? Layout.bRightCollapsed
																								 : Layout.bBottomCollapsed };
	bCollapsed = !bShownCollapsed;
	if (bShownCollapsed)
	{
		Docks.bAutoCollapse = false;
	}
	RebuildLater();
}

void EditorScene::RebuildLater()
{
	bRebuildPending = true;
	runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(0.0f), cocos2d::CallFunc::create([this]()
																			  {
		bRebuildPending = false;
		BuildDocks();
		ApplyLayout(); }),
		nullptr));
}

LayoutWidget* EditorScene::CreateDock(const int InDock, const model::RectF& InRect, const bool bInCollapsed, const TArray<std::string>& InTabKeys,
	const std::size_t InActiveTab, const TFunction<void(std::size_t), UiCallbackInlineSize>& InOnTab)
{
	const auto OnTab{ MakeSharedValue<const TFunction<void(std::size_t), UiCallbackInlineSize>>(InOnTab) };
	LayoutWidget* const Dock = LayoutWidget::Create(bInCollapsed ? DockStripId : ids::widgets::Dock);
	if (!Dock)
	{
		return nullptr;
	}
	Dock->SetFixedSize(ToCocosSize(InRect.Size));
	Dock->setPosition(ToCocos(InRect.GetCenter()));
	DocksLayer->addChild(Dock);

	LayoutWidget* const Header = bInCollapsed ? Dock : Dock->FindWidget("header");
	LayoutWidget* const TabsRow = bInCollapsed || !Header ? nullptr : Header->FindWidget("tabs");
	LayoutWidget* const Handle = Header ? Header->FindWidget("handle") : nullptr;
	if (TabsRow)
	{
		const TArray<LayoutWidget*> Tabs{ Header->SetListCount("tabs", InTabKeys.Size()) };
		for (std::size_t Index = 0; Index < Tabs.Size(); ++Index)
		{
			LayoutWidget* const TabWidget = Tabs[Index];
			TabWidget->SetText("text", editor::Text(InTabKeys[Index]));
			const bool bActive{ Index == InActiveTab };
			TabWidget->SetPartColors("background", bActive ? "button_pressed" : "panel", bActive ? "selection" : "button_border");
			if (bActive)
			{
				TabWidget->SetTextColor("text", widgets::colors::TextNormal());
			}
			DockTabs[InDock].PushBack(TabWidget);
			TabWidget->SetClickHandler([OnTab, Index]()
				{ OnTab->Get()(Index); });
		}
	}
	if (Handle)
	{
		const char* const Open = InDock == LeftDock ? "<" : InDock == RightDock ? ">"
																				: "v";
		const char* const Closed = InDock == LeftDock ? ">" : InDock == RightDock ? "<"
																				  : "^";
		Handle->SetText("text", bInCollapsed ? Closed : Open);
		if (bInCollapsed)
		{
			Handle->SetFixedSize(cocos2d::Size(std::max(1.0f, InRect.Size.X - 8.0f), std::max(1.0f, InRect.Size.Y - 8.0f)));
			Dock->SetClickHandler([this, InDock]()
				{ ToggleDock(InDock); });
		}
		Handle->SetClickHandler([this, InDock]()
			{ ToggleDock(InDock); });
		DockHandles[InDock] = Handle;
	}
	return Dock;
}

void EditorScene::BuildDocks()
{
	DocksLayer->removeAllChildren();
	PaletteTiles.Clear();
	DockHandles.fill(nullptr);
	for (auto& Tabs : DockTabs)
	{
		Tabs.Clear();
	}
	HistoryRows.Clear();
	LibraryPanel.ClearRows();
	EnemyStepper = nullptr;
	Layout = model::EditorLayout(editor::Style().Layout).Compute(GetScreenBounds(), Docks);

	LayoutWidget* const Left = CreateDock(LeftDock, Layout.LeftDock, Layout.bLeftCollapsed, { "EDITOR_TAB_LIBRARY", "EDITOR_TAB_MAP" }, LeftTab,
		[this](const std::size_t InTab)
		{ LeftTab = InTab; RebuildLater(); });
	if (Left && !Layout.bLeftCollapsed)
	{
		FillLeftBody(Left);
	}

	TArray<std::string> PaletteKeys;
	for (const model::EditorTab& Tab : Palette.GetTabs())
	{
		PaletteKeys.PushBack(Tab.NameKey);
	}
	LayoutWidget* const Bottom = CreateDock(BottomDock, Layout.BottomDock, Layout.bBottomCollapsed, PaletteKeys, ActiveTab,
		[this](const std::size_t InTab)
		{ SelectTab(InTab); });
	if (Bottom && !Layout.bBottomCollapsed)
	{
		FillBottomBody(Bottom);
	}

	LayoutWidget* const Right = CreateDock(RightDock, Layout.RightDock, Layout.bRightCollapsed, { "EDITOR_TAB_HISTORY", "EDITOR_TAB_SCRIPT" }, RightTab,
		[this](const std::size_t InTab)
		{ RightTab = InTab; RebuildLater(); });
	if (Right && !Layout.bRightCollapsed)
	{
		FillRightBody(Right);
	}
}

void EditorScene::FillLeftBody(LayoutWidget* const InDock)
{
	LayoutWidget* const Body = InDock->FindWidget("body");
	if (!Body)
	{
		return;
	}
	if (LeftTab == MapTab)
	{
		LayoutWidget* const Panel = LayoutWidget::Create(ids::widgets::EditorLevel);
		if (Panel)
		{
			Panel->SetFixedSize(cocos2d::Size(InDock->GetInnerWidth(), 0.0f));
			FillLevelGroup(Panel);
			Body->AppendNode(Panel);
		}
		return;
	}
	LibraryPanel.Fill(Body, InDock->GetInnerWidth());
}

void EditorScene::FillBottomBody(LayoutWidget* const InDock)
{
	LayoutWidget* const Body = InDock->FindWidget("body");
	LayoutWidget* const Panel = Body ? LayoutWidget::Create(ids::widgets::EditorPalette) : nullptr;
	if (!Panel)
	{
		return;
	}
	Panel->SetFixedSize(cocos2d::Size(InDock->GetInnerWidth(), 0.0f));
	FillPaletteOptions(Panel->FindWidget("options"));
	PaletteTiles = Panel->SetListCount("tiles", TabEntries.Size());
	for (std::size_t Index = 0; Index < PaletteTiles.Size(); ++Index)
	{
		LayoutWidget* const TileWidget = PaletteTiles[Index];
		const model::EditorPaletteEntry& Entry{ Palette.GetEntries()[TabEntries[Index]] };
		FillPaletteTile(TileWidget, Entry);
		TileWidget->SetPartOpacity("selection", TabEntries[Index] == SelectedEntry ? 1.0f : 0.0f);
		TileWidget->SetClickHandler([this, Index]()
			{ SelectItem(Index); });
	}
	Body->AppendNode(Panel);
}

void EditorScene::FillPaletteTile(LayoutWidget* const InTile, const model::EditorPaletteEntry& InEntry)
{
	switch (InEntry.Icon)
	{
	case model::PaletteIcon::Erase:
		InTile->SetPartColors("swatch", "bad", "");
		break;
	case model::PaletteIcon::Swatch:
		InTile->SetPartFillColor("swatch", InEntry.Tint);
		break;
	case model::PaletteIcon::Point:
		InTile->SetPartVisible("dot", true);
		InTile->SetPartVisible("label", true);
		InTile->SetText("label", InEntry.NameKey);
		break;
	default:
		InTile->SetIconFrame("icon", Map.GetEntryFrame(InEntry));
		break;
	}
}

void EditorScene::FillRightBody(LayoutWidget* const InDock)
{
	LayoutWidget* const Body = InDock->FindWidget("body");
	LayoutWidget* const Panel = Body ? LayoutWidget::Create(RightTab == 1 ? ids::widgets::EditorScript : ids::widgets::EditorHistory) : nullptr;
	if (!Panel)
	{
		return;
	}
	Panel->SetFixedSize(cocos2d::Size(InDock->GetInnerWidth(), 0.0f));
	if (RightTab == 1)
	{
		Panel->SetText("info", Workspace.GetLevel().Script.Steps.IsEmpty() ? editor::Text("EDITOR_SCRIPT_EMPTY") : std::to_string(Workspace.GetLevel().Script.Steps.Size()));
	}
	else
	{
		FillHistory(Panel);
	}
	Body->AppendNode(Panel);
}

void EditorScene::FillHistory(LayoutWidget* const InPanel)
{
	LayoutWidget* const Buttons = InPanel->FindWidget("buttons");
	LayoutWidget* const UndoButton = Buttons->FindWidget("first");
	UndoButton->SetEnabled(Workspace.GetHistory().CanUndo());
	UndoButton->SetClickHandler([this]()
		{ Undo(); });
	LayoutWidget* const RedoButton = Buttons->FindWidget("second");
	RedoButton->SetEnabled(Workspace.GetHistory().CanRedo());
	RedoButton->SetClickHandler([this]()
		{ Redo(); });

	const std::size_t Size{ Workspace.GetHistory().GetSize() };
	const std::size_t Visible{ std::min<std::size_t>(Size + 1, MaxHistoryRows) };
	std::size_t First{ Workspace.GetHistory().GetStep() + 1 > Visible ? Workspace.GetHistory().GetStep() + 1 - Visible : 0 };
	First = std::min(First, Size + 1 - Visible);
	HistoryRows = InPanel->SetListCount("rows", Visible);
	for (std::size_t Index = 0; Index < HistoryRows.Size(); ++Index)
	{
		const std::size_t Step{ First + Index };
		const bool bStart{ Step == 0 };
		const model::EditorCommand* const Command = bStart ? nullptr : &Workspace.GetHistory().GetCommand(Step - 1);
		LayoutWidget* const Line = HistoryRows[Index];
		editor::SetRow(Line, bStart ? editor::Text("EDITOR_HISTORY_START") : editor::Text(std::string(model::GetHistoryTextKey(Command->GetKind()))),
			bStart ? std::string() : Command->GetDetail(), Step == Workspace.GetHistory().GetStep(), [this, Step]()
			{ JumpToStep(Step); });
		Line->SetPartOpacity("text", Step <= Workspace.GetHistory().GetStep() ? 1.0f : FutureRowOpacity);
	}
}

void EditorScene::SelectTab(const std::size_t InTab)
{
	if (InTab >= Palette.GetTabs().Size())
	{
		return;
	}
	ActiveTab = InTab;
	TabEntries = Palette.GetEntriesOfTab(ActiveTab);
	SelectedEntry = TabEntries.IsEmpty() ? SelectedEntry : TabEntries.Front();
	if (DocksLayer)
	{
		Map.RedrawChrome();
		RebuildLater();
	}
}

void EditorScene::SelectItem(const std::size_t InTabItem)
{
	if (InTabItem >= TabEntries.Size())
	{
		return;
	}
	SelectedEntry = TabEntries[InTabItem];
	for (std::size_t Index = 0; Index < PaletteTiles.Size() && Index < TabEntries.Size(); ++Index)
	{
		PaletteTiles[Index]->SetPartOpacity("selection", Index == InTabItem ? 1.0f : 0.0f);
	}
	Map.RedrawChrome();
}

bool EditorScene::OnTouchBegan(const model::Vec2f& InPoint)
{
	Drag = DragMode::None;
	bFirstPoint = true;
	if (Menu.IsOpen())
	{
		Menu.Close();
		return true;
	}
	if (Layout.HorizontalBar.Contains(InPoint) && Map.GetViewport().CanScrollX())
	{
		Drag = DragMode::HorizontalBar;
	}
	else if (Layout.VerticalBar.Contains(InPoint) && Map.GetViewport().CanScrollY())
	{
		Drag = DragMode::VerticalBar;
	}
	else if (Layout.Minimap.Contains(InPoint) && (Map.GetViewport().CanScrollX() || Map.GetViewport().CanScrollY()))
	{
		Drag = DragMode::Minimap;
	}
	else if (Layout.MapView.Contains(InPoint))
	{
		Drag = DragMode::Paint;
	}
	if (Drag == DragMode::None)
	{
		return false;
	}
	OnTouchMoved(InPoint);
	return true;
}

void EditorScene::OnTouchMoved(const model::Vec2f& InPoint)
{
	switch (Drag)
	{
	case DragMode::Paint:
		if (bFirstPoint || Tools.RepeatsOnDrag())
		{
			ClickAt(InPoint);
		}
		bFirstPoint = false;
		break;
	case DragMode::HorizontalBar:
		Map.GetViewport().ScrollToHorizontalThumb(Layout.HorizontalBar, InPoint.X);
		Map.ApplyScroll();
		break;
	case DragMode::VerticalBar:
		Map.GetViewport().ScrollToVerticalThumb(Layout.VerticalBar, InPoint.Y);
		Map.ApplyScroll();
		break;
	case DragMode::Minimap:
		Map.GetViewport().CenterOn(Map.GetViewport().MinimapToContent(Layout.Minimap, InPoint));
		Map.ApplyScroll();
		break;
	case DragMode::None:
		break;
	}
}

void EditorScene::OnTouchEnded()
{
	Drag = DragMode::None;
}

void EditorScene::ClickAt(const model::Vec2f& InPoint)
{
	model::EditorCell Cell;
	if (!Map.FindCellAt(InPoint, Cell))
	{
		return;
	}
	const model::PaletteLayer Layer{ GetActiveLayer() };
	if (Layer == model::PaletteLayer::Points)
	{
		ClickPoint(Cell);
		return;
	}
	if (Layer == model::PaletteLayer::Floor)
	{
		ClickFloor(Cell);
		return;
	}
	if (auto Command = Tools.Click(Workspace.GetDocument(), Cell, GetSelectedTile()))
	{
		Execute(std::move(Command));
	}
	Map.UpdateSelectionMark();
	if (Tools.HasSelection() && Tools.GetTool() == model::EditorTool::Select)
	{
		JumpToPaletteTile(Workspace.GetDocument().GetTile(Tools.GetSelection()));
	}
}

void EditorScene::JumpToPaletteTile(const char InTile)
{
	const auto& Entries{ Palette.GetEntries() };
	for (std::size_t Index = 0; Index < Entries.Size(); ++Index)
	{
		if (Entries[Index].Tile == InTile)
		{
			SelectTab(Entries[Index].Tab);
			SelectedEntry = Index;
			return;
		}
	}
}

void EditorScene::SetTool(const model::EditorTool InTool)
{
	Tools.SetTool(InTool);
	Map.UpdateSelectionMark();
}

void EditorScene::Undo()
{
	if (Workspace.GetHistory().Undo(Workspace.GetDocument()))
	{
		AfterHistoryChange();
	}
}

void EditorScene::Redo()
{
	if (Workspace.GetHistory().Redo(Workspace.GetDocument()))
	{
		AfterHistoryChange();
	}
}

void EditorScene::JumpToStep(const std::size_t InStep)
{
	if (Workspace.GetHistory().JumpTo(Workspace.GetDocument(), InStep))
	{
		AfterHistoryChange();
	}
}

void EditorScene::AfterHistoryChange()
{
	if (!Map.IsMapSizeShown())
	{
		ApplyLayout();
		Map.RedrawAllCells();
	}
	else
	{
		Map.SyncCells();
	}
	UpdateEnemyLabel();
	Map.UpdateSelectionMark();
	Map.RedrawChrome();
	RebuildLater();
}

void EditorScene::OpenMenu(const model::Vec2f& InPoint)
{
	model::EditorCell Cell;
	const bool bOnCell{ Map.FindCellAt(InPoint, Cell) };
	model::EditorMenuContext Context;
	Context.bOnObject = bOnCell && HasLayerItemAt(Cell);
	Context.bCanMove = GetActiveLayer() == model::PaletteLayer::Ground;
	Context.Tool = Tools.GetTool();
	Context.bCanUndo = Workspace.GetHistory().CanUndo();
	Context.bCanRedo = Workspace.GetHistory().CanRedo();
	Menu.Open(InPoint, Context, [this, Cell](const model::EditorMenuAction InAction)
		{ RunMenuAction(InAction, Cell); });
}

void EditorScene::RunMenuAction(const model::EditorMenuAction InAction, const model::EditorCell& InCell)
{
	model::EditorTool Tool;
	if (model::GetToolOfAction(InAction, Tool))
	{
		SetTool(Tool);
		return;
	}
	switch (InAction)
	{
	case model::EditorMenuAction::GoToCategory:
		if (GetActiveLayer() == model::PaletteLayer::Ground)
		{
			JumpToPaletteTile(Workspace.GetDocument().GetTile(InCell));
		}
		else
		{
			SelectLayerEntry(InCell);
		}
		break;
	case model::EditorMenuAction::Remove:
		RemoveLayerItemAt(InCell);
		break;
	case model::EditorMenuAction::MoveObject:
		Tools.BeginMove(Workspace.GetDocument(), InCell);
		Map.UpdateSelectionMark();
		break;
	case model::EditorMenuAction::Undo:
		Undo();
		break;
	case model::EditorMenuAction::Redo:
		Redo();
		break;
	default:
		break;
	}
}

void EditorScene::Execute(TUniquePtr<model::EditorCommand> InCommand)
{
	Workspace.GetHistory().Execute(Workspace.GetDocument(), std::move(InCommand));
	AfterHistoryChange();
}

void EditorScene::ChangeEnemyCount(const int InDelta)
{
	const int Count{ std::atoi(Workspace.GetDocument().GetProperty(std::string(editor::ShowEnemiesKey)).c_str()) };
	const int Next{ std::max(editor::Style().MinEnemies, std::min(editor::Style().MaxEnemies, Count + InDelta)) };
	if (Next != Count)
	{
		Execute(MakeUnique<model::SetPropertyCommand>(std::string(editor::ShowEnemiesKey), std::to_string(Next)));
	}
}

void EditorScene::UpdateEnemyLabel()
{
	if (EnemyStepper)
	{
		EnemyStepper->SetText("value", Workspace.GetDocument().GetProperty(std::string(editor::ShowEnemiesKey)));
	}
}

void EditorScene::BindZoomSlider(LayoutWidget* const InRow)
{
	const float MinZoom{ editor::Style().MinZoom };
	const float Span{ std::log(editor::Style().MaxZoom / MinZoom) };
	const auto ShowZoom = [this, InRow]()
	{
		InRow->SetText("value", (Map.IsAutoZoom() ? editor::Text("EDITOR_AUTO") + " " : std::string()) + std::to_string(static_cast<int>(std::lround(Map.GetZoom() * 100.0f))) + "%");
	};
	ShowZoom();
	LayoutWidget* const Slider = InRow->FindWidget("slider");
	Slider->SetSliderValue(std::log(Map.GetZoom() / MinZoom) / Span);
	Slider->SetSliderHandler([this, MinZoom, Span, ShowZoom](const float InValue)
		{
		SetZoom(MinZoom * std::exp(InValue * Span));
		ShowZoom(); });
}

void EditorScene::FillLevelGroup(LayoutWidget* const InLevel)
{
	EnemyStepper = InLevel->FindWidget("enemies");
	BindZoomSlider(InLevel->FindWidget("zoom"));
	SetStepper(InLevel, "enemies", std::string(), [this]()
		{ ChangeEnemyCount(-1); }, [this]()
		{ ChangeEnemyCount(1); });
	UpdateEnemyLabel();

	BindLayoutStepper(InLevel, "width", std::to_string(Workspace.GetDocument().GetColumnCount()), 0);
	BindLayoutStepper(InLevel, "height", std::to_string(Workspace.GetDocument().GetRowCount()), 1);
	InLevel->BindClick("fit", [this]()
		{ FitMap(); RebuildLater(); });
	InLevel->BindClick("save", [this]()
		{ Workspace.Save(LibraryPanel.GetSaveCampaign()); });
	InLevel->BindClick("play", [this]()
		{ Test(); });
	InLevel->BindClick("clear", [this]()
		{ Workspace.ResetMap(); });
	InLevel->BindClick("back", []()
		{ SwitchScene(MenuScene::CreateScene()); });
}

void EditorScene::BindLayoutStepper(LayoutWidget* const InOwner, const std::string_view InId, const std::string& InValue, const int InKind)
{
	SetStepper(InOwner, InId, InValue, [this, InKind]()
		{ StepLayoutValue(InKind, -1); }, [this, InKind]()
		{ StepLayoutValue(InKind, 1); });
}

void EditorScene::FillPaletteOptions(LayoutWidget* const InOptions)
{
	Map.SyncTileset(Workspace.GetLevel().Tileset);
	SetStepper(InOptions, "tileset", Map.GetTileset(), [this]()
		{ ChangeTileset(-1); }, [this]()
		{ ChangeTileset(1); });
	for (const model::EditorPaletteEntry& Entry : Palette.GetEntries())
	{
		if (Entry.Icon == model::PaletteIcon::TilesetFrame)
		{
			InOptions->FindWidget("tileset")->SetIconFrame("icon", Map.GetEntryFrame(Entry));
			break;
		}
	}
}

void EditorScene::ChangeTileset(const int InStep)
{
	const ResourceManifest Manifest;
	const TArray<std::string> Names{ Manifest.GetTilesetNames() };
	if (Names.IsEmpty())
	{
		return;
	}
	int Index{ 0 };
	for (int I = 0; I < static_cast<int>(Names.Size()); ++I)
	{
		if (Names[I] == Map.GetTileset())
		{
			Index = I;
		}
	}
	const int Count{ static_cast<int>(Names.Size()) };
	Workspace.GetLevel().Tileset = Names[(Index + InStep + Count) % Count];
	Map.SyncTileset(Workspace.GetLevel().Tileset);
	Map.RedrawAllCells();
	RebuildLater();
}

void EditorScene::ResizeMap(const int InColumnsDelta, const int InRowsDelta)
{
	const int Columns{ Workspace.GetDocument().GetColumnCount() + InColumnsDelta };
	const int Rows{ Workspace.GetDocument().GetRowCount() + InRowsDelta };
	if (Columns < model::EditorDocument::MinSide || Rows < model::EditorDocument::MinSide || Columns > model::EditorDocument::MaxSide || Rows > model::EditorDocument::MaxSide)
	{
		return;
	}
	Execute(MakeUnique<model::ResizeMapCommand>(Rows, Columns, model::ResizeAnchor::TopLeft));
}

void EditorScene::StepLayoutValue(const int InKind, const int InStep)
{
	if (InKind == 0)
	{
		ResizeMap(InStep, 0);
	}
	else if (InKind == 1)
	{
		ResizeMap(0, InStep);
	}
}

void EditorScene::ClickPoint(const model::EditorCell& InCell)
{
	const std::string Name{ GetSelectedPoint() };
	const bool bRemove{ Name.empty() || Tools.GetTool() == model::EditorTool::Eraser };
	const model::LevelPoint* const Existing = Workspace.GetDocument().GetLayers().FindPointAt(InCell.Column, InCell.Row);
	if (bRemove && !Existing)
	{
		return;
	}
	Execute(MakeUnique<model::SetPointCommand>(InCell, bRemove ? std::string() : Name));
}

void EditorScene::ClickFloor(const model::EditorCell& InCell)
{
	SetFloorCell(InCell, Tools.GetTool() == model::EditorTool::Eraser ? tiles::Empty : GetSelectedFloor());
}

void EditorScene::SetFloorCell(const model::EditorCell& InCell, const char InFloor)
{
	if (!Workspace.GetDocument().IsInside(InCell) || Workspace.GetDocument().GetFloorTile(InCell) == InFloor)
	{
		return;
	}
	Execute(MakeUnique<model::SetFloorCommand>(InCell, InFloor));
}

void EditorScene::Test()
{
	if (Workspace.CheckLevel() && LevelLoader::SaveCustom(Workspace.GetLevel()))
	{
		SwitchScene(GameScene::CreateCustomScene(GameScene::Origin::Editor));
	}
}

void EditorScene::ShowMessage(const std::string& InText, const bool bInGood)
{
	const viewmodel::WidgetStyle& Toast{ GameContext::Get<UiStyle>().GetWidgets() };
	auto CurrentLabel{ widgets::CreateLabel(InText, Toast.ToastFontSize, bInGood ? widgets::colors::Good() : widgets::colors::Bad()) };
	CurrentLabel->setPosition(GetScreenBounds().GetCenter().X, editor::Style().MessageBottom);
	widgets::AddOutline(CurrentLabel);
	addChild(CurrentLabel, ZMessage);
	CurrentLabel->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(Toast.ToastShowTime), cocos2d::FadeOut::create(Toast.ToastFadeTime),
		cocos2d::RemoveSelf::create(), nullptr));
}

void EditorScene::ScrollMap(const model::Vec2f& InDelta)
{
	Map.Scroll(InDelta);
}

float EditorScene::GetTileSize() const
{
	return Map.GetTileSize();
}

void EditorScene::SetZoom(const float InZoom)
{
	Map.SetZoom(InZoom);
}

void EditorScene::FitMap()
{
	Map.FitMap();
}

std::size_t EditorScene::CountLibraryLevelsThatFailToOpen(const model::LibrarySource InSource)
{
	return Workspace.CountLibraryLevelsThatFailToOpen(InSource);
}

void EditorScene::ApplyLayout()
{
	Layout = model::EditorLayout(editor::Style().Layout).Compute(GetScreenBounds(), Docks);
	Map.Rebuild();
}
} // namespace game::view::cocos
