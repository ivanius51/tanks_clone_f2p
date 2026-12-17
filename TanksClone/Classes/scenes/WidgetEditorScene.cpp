#include "scenes/WidgetEditorScene.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include "core/BuildInfo.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/editor/EditorLibrary.h"
#include "model/base/ResourceId.h"
#include "model/editor/JsonTextMerge.h"
#include "model/ui/ListScroll.h"
#include "scenes/MenuScene.h"
#include "scenes/UpgradesScene.h"
#include "scenes/SceneUtils.h"
#include "services/DevFiles.h"
#include "services/UiStyle.h"
#include "ui/LayoutWidget.h"
#include "ui/imgui/WidgetEditPanel.h"
#include "ui/MenuBuilder.h"
#include "services/StringsManager.h"
#include "ui/Widgets.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{

namespace
{
	constexpr float Margin{ 16.0f };
	constexpr float RowHeight{ 30.0f };
	constexpr float TreeRowHeight{ 16.0f };
	constexpr float ButtonHeight{ 28.0f };
	constexpr float StepButtonWidth{ 34.0f };
	constexpr float SidePanelWidth{ 290.0f };
	constexpr float TreeWidth{ 240.0f };
	constexpr float TopBarHeight{ 52.0f };
	constexpr float BottomBarHeight{ 28.0f };
	constexpr float PanelRowHeight{ 26.0f };
	constexpr int StyleRow{ -2 };
	constexpr float PickerWidth{ 600.0f };
	constexpr float PickerRowHeight{ 20.0f };
	constexpr int PickerRows{ 24 };
	constexpr float PickerTitleHeight{ 28.0f };
	constexpr float TreeIndent{ 12.0f };
	constexpr int CardColumns{ 5 };
	constexpr float CardGap{ 10.0f };
	constexpr float CardTitleHeight{ 18.0f };
	constexpr float ZoomLevels[] = { 0.25f, 0.33f, 0.5f, 0.67f, 0.8f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f };
	/** A picture that fits keeps this much of the viewport free around it. */
	constexpr float FitShare{ 0.95f };
	constexpr int MaxNesting{ 8 };
	// the section tabs of a menu, sized as the settings screen has them
	constexpr float TabWidth{ 150.0f };
	constexpr float TabHeight{ 40.0f };
	constexpr float TabFontSize{ 18.0f };
	constexpr int WheelRows{ 3 };

	std::string Short(const float InValue)
	{
		return cocos2d::StringUtils::format("%g", InValue);
	}

	std::string NameOfFile(const config_refs::GroupEntry& InEntry)
	{
		return InEntry.Id.substr(ids::config_groups::Widgets.size());
	}

	std::string NameOfPart(const viewmodel::WidgetPart InPart)
	{
		switch (InPart)
		{
		case viewmodel::WidgetPart::Widget:
			return "widget";
		case viewmodel::WidgetPart::Label:
			return "label";
		case viewmodel::WidgetPart::Icon:
			return "icon";
		case viewmodel::WidgetPart::Image:
			return "image";
		case viewmodel::WidgetPart::Rect:
			return "rect";
		case viewmodel::WidgetPart::Ring:
			return "ring";
		case viewmodel::WidgetPart::Bar:
			return "bar";
		case viewmodel::WidgetPart::Glyph:
			return "glyph";
		case viewmodel::WidgetPart::Spacer:
			return "spacer";
		}
		return "";
	}

	bool InMenuMode(const viewmodel::MenuEditSession* const InMenu)
	{
		return InMenu && (InMenu->HasSelection() || InMenu->IsStyleSelected());
	}

	/** Writes the changes of an edit into the source file as it was written, and into the running copy of it. */
	bool WriteConfig(const std::string& InRoot, const std::string& InPath, const std::string& InBefore, const std::string& InAfter)
	{
		const std::string Source{ model::JoinSourcePath(InRoot, InPath) };
		std::ifstream In(Source, std::ios::binary);
		std::stringstream Original;
		Original << In.rdbuf();
		In.close();
		return dev_files::Write(InRoot, InPath, model::json_text::Merge(Original.str(), InBefore, InAfter));
	}

	cocos2d::Rect WorldBox(const cocos2d::Node* const InNode)
	{
		const cocos2d::Rect Local{ InNode->getBoundingBox() };
		const cocos2d::Node* const Parent = InNode->getParent();
		const cocos2d::Vec2 A{ Parent->convertToWorldSpace(Local.origin) };
		const cocos2d::Vec2 B{ Parent->convertToWorldSpace(Local.origin + Local.size) };
		return cocos2d::Rect(std::min(A.x, B.x), std::min(A.y, B.y), std::abs(B.x - A.x), std::abs(B.y - A.y));
	}

	cocos2d::Rect OwnBox(const cocos2d::Node* const InWidget)
	{
		const cocos2d::Size Size{ InWidget->getContentSize() };
		const cocos2d::Vec2 A{ InWidget->convertToWorldSpace(cocos2d::Vec2(-Size.width / 2, -Size.height / 2)) };
		const cocos2d::Vec2 B{ InWidget->convertToWorldSpace(cocos2d::Vec2(Size.width / 2, Size.height / 2)) };
		return cocos2d::Rect(std::min(A.x, B.x), std::min(A.y, B.y), std::abs(B.x - A.x), std::abs(B.y - A.y));
	}
}

cocos2d::Scene* WidgetEditorScene::CreateScene()
{
	return WidgetEditorScene::create();
}

bool WidgetEditorScene::init()
{
	if (!Scene::init())
	{
		return false;
	}
	addChild(widgets::CreateScreenBackground());
	Files = config_refs::ListGroupEntries(ids::config_groups::Widgets);
	widgets::AddBackKeyHandler(this, []()
		{ SwitchScene(MenuScene::CreateScene()); });

	auto* const Touch = cocos2d::EventListenerTouchOneByOne::create();
	Touch->onTouchBegan = [this](cocos2d::Touch* const InTouch, cocos2d::Event*)
	{ return !ImGuiPanel.WantsMouse() && PickAt(InTouch->getLocation()); };
	_eventDispatcher->addEventListenerWithSceneGraphPriority(Touch, this);
	auto* const Mouse = cocos2d::EventListenerMouse::create();
	Mouse->onMouseScroll = [this](cocos2d::Event* const InEvent)
	{
		const auto* const Scroll = static_cast<cocos2d::EventMouse*>(InEvent);
		if (ImGuiPanel.WantsMouse())
		{
			return;
		}
		if (!PickerNode && ViewIndex >= 0 && GetViewportArea().containsPoint(cocos2d::Vec2(Scroll->getCursorX(), Scroll->getCursorY())))
		{
			StepZoom(Scroll->getScrollY() > 0 ? -1 : 1);
			return;
		}
		if (PickerNode)
		{
			PickerScroll = model::ClampScroll(PickerScroll + (Scroll->getScrollY() > 0 ? -3 : 3), static_cast<int>(PickerEntries.Size()), PickerRows);
			BuildPicker();
		}
		else if (Scroll->getCursorX() < TreeWidth)
		{
			TreeScroll = std::max(0, TreeScroll + (Scroll->getScrollY() > 0 ? WheelRows : -WheelRows));
			Rebuild();
		}
	};
	_eventDispatcher->addEventListenerWithSceneGraphPriority(Mouse, this);

	for (const config_refs::GroupEntry& Entry : config_refs::ListGroupEntries(ids::config_groups::Views))
	{
		Views.PushBack(viewmodel::ViewDef::FromConfig(config_refs::GetConfig(model::ResourceId(Entry.Id)), Entry.Id.substr(ids::config_groups::Views.size())));
	}
	Rebuild();
	return true;
}

void WidgetEditorScene::onExit()
{
	ImGuiPanel.Stop();
	if (IsAnyDirty())
	{
		GameContext::Get<UiStyle>().ReloadWidgets();
	}
	Scene::onExit();
}

viewmodel::WidgetEditSession& WidgetEditorScene::GetSession(const std::string& InFile)
{
	TUniquePtr<viewmodel::WidgetEditSession>& Found{ Sessions[InFile] };
	if (!Found)
	{
		const viewmodel::WidgetDef* const Def = GameContext::Get<UiStyle>().FindWidget(InFile);
		Found = MakeUnique<viewmodel::WidgetEditSession>(Def ? *Def : viewmodel::WidgetDef());
	}
	return *Found;
}

viewmodel::WidgetEditSession& WidgetEditorScene::GetActive()
{
	return GetSession(ActiveFile);
}

bool WidgetEditorScene::IsAnyDirty() const
{
	const auto bIsDirty = [](const auto& InEntry)
	{ return InEntry.Value->IsDirty(); };
	return std::any_of(Sessions.begin(), Sessions.end(), bIsDirty) || std::any_of(MenuSessions.begin(), MenuSessions.end(), bIsDirty);
}

bool WidgetEditorScene::ShowView(const std::string& InId)
{
	const auto Found = std::find_if(Views.begin(), Views.end(), [&InId](const viewmodel::ViewDef& InView)
		{ return InView.Id == InId; });
	if (Found == Views.end())
	{
		return false;
	}
	OpenView(static_cast<int>(Found - Views.begin()));
	return ViewIndex >= 0;
}

void WidgetEditorScene::OpenView(const int InIndex)
{
	const int Count{ static_cast<int>(Views.Size()) };
	ViewIndex = ((InIndex % Count) + Count) % Count;
	const viewmodel::ViewDef& View{ Views[static_cast<size_t>(ViewIndex)] };
	const viewmodel::MenuDef* const Menu = View.Menu.empty() ? nullptr : GameContext::Get<UiStyle>().FindMenu(View.Menu);
	const std::string Root{ Menu ? Menu->Root : View.Root };
	const auto Found = std::find_if(Files.begin(), Files.end(), [&Root](const config_refs::GroupEntry& InEntry)
		{ return NameOfFile(InEntry) == Root; });
	if (Found == Files.end())
	{
		ViewIndex = -1;
		Rebuild();
		SetMessage("View root widget not found: " + Root);
		return;
	}
	RootIndex = static_cast<int>(Found - Files.begin());
	BackRoots.Clear();
	ActiveMenu = nullptr;
	if (Menu)
	{
		TUniquePtr<viewmodel::MenuEditSession>& MenuSession{ MenuSessions[Menu->Id] };
		if (!MenuSession)
		{
			MenuSession = MakeUnique<viewmodel::MenuEditSession>(*Menu);
		}
		ActiveMenu = MenuSession.Get();
		ActiveMenu->Select(viewmodel::MenuEditSession::NoneSelected);
	}
	ActiveFile = Root;
	ActiveChain.Clear();
	TreeScroll = 0;
	MenuSection.clear();
	bFitZoom = true;
	GetActive().Select(viewmodel::WidgetEditSession::WidgetSelected);
	Rebuild();
}

void WidgetEditorScene::ShowList()
{
	ListNode = cocos2d::Node::create();
	addChild(ListNode, 2);
	const float Top{ DesignHeight - 2 * Margin - ButtonHeight - 20.0f };
	auto* const Title = widgets::CreateLabel("Views: pick a window to edit", 20.0f);
	Title->setPosition(DesignWidth / 2, Top + 14.0f);
	ListNode->addChild(Title);
	auto* const Frames = cocos2d::DrawNode::create();
	ListNode->addChild(Frames);
	const int Count{ static_cast<int>(Views.Size()) };
	const int CardRows{ std::max(1, (Count + CardColumns - 1) / CardColumns) };
	const cocos2d::Size Cell((DesignWidth - 2 * Margin) / CardColumns, (Top - 2 * Margin) / CardRows);
	Cards.Clear();
	for (int Index = 0; Index < Count; ++Index)
	{
		const cocos2d::Rect Card(Margin + (Index % CardColumns) * Cell.width + CardGap / 2, Top - (Index / CardColumns + 1) * Cell.height + CardGap / 2,
			Cell.width - CardGap, Cell.height - CardGap);
		Cards.PushBack(Card);
		Frames->drawSolidRect(Card.origin, Card.origin + Card.size, cocos2d::Color4F(0.06f, 0.07f, 0.1f, 1.0f));
		Frames->drawRect(Card.origin, Card.origin + Card.size, cocos2d::Color4F(0.3f, 0.34f, 0.45f, 1.0f));
		AddPreview(Index, Card);
		auto* const Name = widgets::CreateLabel(Views[static_cast<size_t>(Index)].Title, 12.0f);
		Name->setPosition(Card.getMidX(), Card.getMinY() + CardTitleHeight / 2);
		ListNode->addChild(Name, 1);
	}
	auto* const Back = widgets::Button::create("Back", cocos2d::Size(80.0f, ButtonHeight), []()
		{ SwitchScene(MenuScene::CreateScene()); });
	Back->setPosition(Margin + 40.0f, DesignHeight - Margin - ButtonHeight / 2);
	ListNode->addChild(Back);
	// The upgrade tree is not a widget file: it is dragged on its own screen.
	constexpr float TreeButtonWidth{ 240.0f };
	auto* const TreeButton = widgets::Button::create("Upgrade tree (drag)", cocos2d::Size(TreeButtonWidth, ButtonHeight), []()
		{ SwitchScene(UpgradesScene::CreateLayoutEditor()); });
	TreeButton->setPosition(DesignWidth - Margin - TreeButtonWidth / 2, DesignHeight - Margin - ButtonHeight / 2);
	ListNode->addChild(TreeButton);
	Message = widgets::CreateLabel(Views.IsEmpty() ? "No views in configs/ui/views" : "", 14.0f);
	Message->setPosition(DesignWidth / 2, Margin);
	ListNode->addChild(Message);
}

void WidgetEditorScene::AddPreview(const int InIndex, const cocos2d::Rect& InCard)
{
	const viewmodel::ViewDef& View{ Views[static_cast<size_t>(InIndex)] };
	const viewmodel::MenuDef* const Menu = View.Menu.empty() ? nullptr : GameContext::Get<UiStyle>().FindMenu(View.Menu);
	LayoutWidget* const Drawn = LayoutWidget::Create(Menu ? Menu->Root : View.Root);
	if (!Drawn)
	{
		return;
	}
	// filled as the opened view is, through the same members, which are put back right after
	viewmodel::MenuEditSession Session(Menu ? *Menu : viewmodel::MenuDef());
	ViewIndex = InIndex;
	ActiveMenu = Menu ? &Session : nullptr;
	Picture = Drawn;
	MenuSection.clear();
	ApplySamples();
	ViewIndex = -1;
	ActiveMenu = nullptr;
	Picture = nullptr;
	MenuSection.clear();
	MenuButtons.Clear();

	const cocos2d::Size Room(InCard.size.width - CardGap, InCard.size.height - CardTitleHeight - CardGap);
	const cocos2d::Size Content{ Drawn->getContentSize() };
	const float Scale{ std::min({ 1.0f, Room.width / std::max(1.0f, Content.width), Room.height / std::max(1.0f, Content.height) }) };
	Drawn->setScale(Scale);
	Drawn->setPosition(InCard.getMidX(), InCard.getMidY() + CardTitleHeight / 2);
	auto* const Clip = cocos2d::ClippingRectangleNode::create(InCard);
	Clip->addChild(Drawn);
	ListNode->addChild(Clip);
	// a picture only: its buttons must not answer
	_eventDispatcher->removeEventListenersForTarget(Drawn, true);
}

void WidgetEditorScene::ShowRoot(const std::string& InFile)
{
	ActiveFile = InFile;
	ActiveChain.Clear();
	TreeScroll = 0;
	bFitZoom = true;
	GetActive().Select(viewmodel::WidgetEditSession::WidgetSelected);
	Rebuild();
}

void WidgetEditorScene::OpenChild(const std::string& InFile)
{
	const auto Found = std::find_if(Files.begin(), Files.end(), [&InFile](const config_refs::GroupEntry& InEntry)
		{ return NameOfFile(InEntry) == InFile; });
	if (Found == Files.end())
	{
		return;
	}
	BackRoots.PushBack(RootIndex);
	RootIndex = static_cast<int>(Found - Files.begin());
	ActiveMenu = nullptr;
	ShowRoot(InFile);
}

void WidgetEditorScene::CloseChild()
{
	const int Back{ BackRoots.Back() };
	BackRoots.PopBack();
	if (BackRoots.IsEmpty())
	{
		OpenView(ViewIndex);
		return;
	}
	RootIndex = Back;
	ShowRoot(NameOfFile(Files[static_cast<size_t>(Back)]));
}

void WidgetEditorScene::Rebuild()
{
	if (bRebuildQueued)
	{
		return;
	}
	bRebuildQueued = true;
	scheduleOnce([this](const float)
		{
				bRebuildQueued = false;
				RebuildNow(); }, 0.0f, "widget_editor_rebuild");
}

void WidgetEditorScene::RebuildNow()
{
	UiStyle& Style{ GameContext::Get<UiStyle>() };
	for (const auto& Entry : Sessions)
	{
		Style.ReplaceWidget(Entry.Value->GetDef());
	}
	// the picture and the selection frame are the viewport's children: they go with it
	for (cocos2d::Node* const Old : { static_cast<cocos2d::Node*>(Viewport), SidePanel, TopBar, Tree, ListNode })
	{
		if (Old)
		{
			Old->removeFromParent();
		}
	}
	MenuButtons.Clear();
	Picture = nullptr;
	Viewport = nullptr;
	Selection = nullptr;
	SidePanel = nullptr;
	TopBar = nullptr;
	Tree = nullptr;
	ListNode = nullptr;
	Message = nullptr;
	Rows.Clear();
	if (ViewIndex < 0)
	{
		ActiveMenu = nullptr;
		ShowList();
		return;
	}
	AppendRows(NameOfFile(Files[static_cast<size_t>(RootIndex)]), 0, {});
	const viewmodel::MenuDef* const Menu = ActiveMenu ? &ActiveMenu->GetDef() : nullptr;
	if (Menu)
	{
		Rows.PushBack({ "", viewmodel::WidgetEditSession::WidgetSelected, 1, "menu: button size", {}, StyleRow });
	}
	for (size_t Index = 0; Menu && Index < Menu->Items.Size(); ++Index)
	{
		const viewmodel::MenuItemDef& Item{ Menu->Items[Index] };
		std::string Label{ "menu: " + Item.Id + (Item.bDebug ? " [debug]" : "") };
		Label += Item.When.empty() ? "" : " (if " + Item.When + ")";
		Rows.PushBack({ "", viewmodel::WidgetEditSession::WidgetSelected, 1, Label, {}, static_cast<int>(Index) });
	}
	BuildPicture();
	BuildTree();
	BuildSidePanel();
	BuildTopBar();
	DrawSelection();
}

void WidgetEditorScene::AppendRows(const std::string& InFile, const int InDepth, const TArray<std::string>& InChain)
{
	const viewmodel::WidgetDef& Def{ GetSession(InFile).GetDef() };
	if (InChain.IsEmpty())
	{
		Rows.PushBack({ InFile, viewmodel::WidgetEditSession::WidgetSelected, InDepth, InFile, InChain });
	}
	for (size_t Index = 0; Index < Def.Children.Size(); ++Index)
	{
		const viewmodel::WidgetChildDef& Child{ Def.Children[Index] };
		std::string Label{ (Child.Id.empty() ? std::string("-") : Child.Id) + " [" + NameOfPart(Child.Part) };
		Label += Child.Part == viewmodel::WidgetPart::Widget ? ": " + Child.Widget + "]" : "]";
		Rows.PushBack({ InFile, static_cast<int>(Index), InDepth + 1, Label, InChain });
		if (Child.Part == viewmodel::WidgetPart::Widget && static_cast<int>(InChain.Size()) < MaxNesting
			&& GameContext::Get<UiStyle>().FindWidget(Child.Widget))
		{
			TArray<std::string> Deeper{ InChain };
			Deeper.PushBack(Child.Id);
			AppendRows(Child.Widget, InDepth + 2, Deeper);
		}
	}
}

void WidgetEditorScene::BuildPicture()
{
	Picture = LayoutWidget::Create(NameOfFile(Files[static_cast<size_t>(RootIndex)]));
	if (!Picture)
	{
		return;
	}
	const cocos2d::Rect Area{ GetViewportArea() };
	Picture->setPosition(Area.getMidX(), Area.getMidY());
	Viewport = cocos2d::ClippingRectangleNode::create(Area);
	addChild(Viewport, 1);
	Viewport->addChild(Picture, 1);
	Selection = cocos2d::DrawNode::create();
	Viewport->addChild(Selection, 3);
	ApplySamples();
	if (bFitZoom)
	{
		bFitZoom = false;
		FitZoom();
	}
	Picture->setScale(Zoom);
}

void WidgetEditorScene::FitZoom()
{
	const cocos2d::Size Content{ Picture->getContentSize() };
	const cocos2d::Size Room{ GetViewportArea().size * FitShare };
	Zoom = 1.0f;
	// never enlarged: only pictures bigger than the viewport are zoomed out
	for (int Level = static_cast<int>(std::size(ZoomLevels)) - 1; Level >= 0; --Level)
	{
		if (Content.width * Zoom <= Room.width && Content.height * Zoom <= Room.height)
		{
			return;
		}
		Zoom = std::min(Zoom, ZoomLevels[Level]);
	}
}

void WidgetEditorScene::StepZoom(const int InDirection)
{
	const int Count{ static_cast<int>(std::size(ZoomLevels)) };
	int Level{ 0 };
	while (Level < Count - 1 && ZoomLevels[Level] < Zoom - 0.01f)
	{
		++Level;
	}
	Zoom = ZoomLevels[std::clamp(Level + InDirection, 0, Count - 1)];
	Rebuild();
}

cocos2d::Rect WidgetEditorScene::GetViewportArea() const
{
	return cocos2d::Rect(TreeWidth, BottomBarHeight, DesignWidth - TreeWidth - SidePanelWidth, DesignHeight - TopBarHeight - BottomBarHeight);
}

void WidgetEditorScene::ApplyMenu(const viewmodel::MenuDef& InMenu)
{
	LayoutWidget* Container{ Picture };
	size_t Start{ 0 };
	while (!InMenu.Container.empty() && Container && Start <= InMenu.Container.size())
	{
		const size_t End{ InMenu.Container.find('/', Start) };
		Container = Container->FindWidget(InMenu.Container.substr(Start, End == std::string::npos ? std::string::npos : End - Start));
		Start = End == std::string::npos ? InMenu.Container.size() + 1 : End + 1;
	}
	for (const viewmodel::MenuTextDef& Current : InMenu.Texts)
	{
		Picture->SetText(Current.Child, MenuText(Current));
	}
	if (!Container)
	{
		return;
	}
	const cocos2d::Size Size{ widgets::GetMenuButtonSize(InMenu, *Picture) };
	// A menu with sections shows one at a time, with tabs, as the settings screen does; the selected button's wins.
	TArray<std::string> Sections;
	for (const viewmodel::MenuItemDef& Item : InMenu.Items)
	{
		if (!Item.Section.empty() && std::find(Sections.begin(), Sections.end(), Item.Section) == Sections.end())
		{
			Sections.PushBack(Item.Section);
		}
	}
	if (ActiveMenu->HasSelection() && !InMenu.Items[static_cast<size_t>(ActiveMenu->GetSelected())].Section.empty())
	{
		MenuSection = InMenu.Items[static_cast<size_t>(ActiveMenu->GetSelected())].Section;
	}
	if (!Sections.IsEmpty() && std::find(Sections.begin(), Sections.end(), MenuSection) == Sections.end())
	{
		MenuSection = Sections.Front();
	}
	LayoutWidget* const Tabs = Sections.IsEmpty() ? nullptr : Picture->FindWidget("tabs");
	LayoutWidget* const Footer = Sections.IsEmpty() ? nullptr : Picture->FindWidget("footer");
	for (size_t Index = 0; Tabs && Index < Sections.Size(); ++Index)
	{
		const std::string Section{ Sections[Index] };
		auto* const Tab = widgets::Button::create(GameContext::Get<StringsManager>().GetString(Section), widgets::ScaleUi(cocos2d::Size(TabWidth, TabHeight)), [this, Section]()
			{
				MenuSection = Section;
				ActiveMenu->Select(viewmodel::MenuEditSession::NoneSelected);
				Rebuild(); });
		Tab->SetStyle("tab");
		Tab->SetFontSize(TabFontSize);
		Tab->SetActive(Section == MenuSection);
		Tabs->AppendNode(Tab);
	}
	for (const MenuEntry& Entry : ResolveMenuEntries(InMenu, MenuBindings(), true))
	{
		std::string Caption{ Entry.Caption };
		if (Entry.Item->bDebug)
		{
			Caption += "  [debug]";
		}
		if (!Entry.Item->When.empty())
		{
			Caption += "  [if " + Entry.Item->When + "]";
		}
		if (!Entry.Item->Section.empty() && Entry.Item->Section != MenuSection)
		{
			continue;
		}
		const int Index{ static_cast<int>(Entry.Item - InMenu.Items.GetData()) };
		auto* const Button = widgets::Button::create(Caption, Size, [this, Index]()
			{ ActiveMenu->Select(Index); Rebuild(); });
		Button->SetControl(widgets::Button::ControlFromKind(Entry.Item->Kind), Entry.bChecked);
		MenuButtons.Resize(InMenu.Items.Size(), nullptr);
		MenuButtons[static_cast<size_t>(Index)] = Button;
		(Footer && Entry.Item->Section.empty() ? Footer : Container)->AppendNode(Button);
	}
}

void WidgetEditorScene::ApplySamples()
{
	const auto Resolve = [this](const std::string& InPath, const bool bInLastIsPart)
	{
		TArray<std::string> Segments;
		size_t Start{ 0 };
		while (!InPath.empty() && Start <= InPath.size())
		{
			const size_t End{ InPath.find('/', Start) };
			Segments.PushBack(InPath.substr(Start, End == std::string::npos ? std::string::npos : End - Start));
			Start = End == std::string::npos ? InPath.size() + 1 : End + 1;
		}
		std::string Last;
		if (bInLastIsPart && !Segments.IsEmpty())
		{
			Last = Segments.Back();
			Segments.PopBack();
		}
		return std::make_pair(FindOwner(Segments), Last);
	};
	if (!BackRoots.IsEmpty())
	{
		// the view's sample texts are addressed from its own root
		return;
	}
	const viewmodel::ViewDef& View{ Views[static_cast<size_t>(ViewIndex)] };
	if (ActiveMenu)
	{
		ApplyMenu(ActiveMenu->GetDef());
	}
	for (const auto& [Path, Text] : View.Texts)
	{
		const auto [Owner, Part] = Resolve(Path, true);
		if (Owner)
		{
			Owner->SetText(Part, Text);
		}
	}
	for (const viewmodel::ViewItemDef& Item : View.Items)
	{
		LayoutWidget* const Container = Resolve(Item.Path, false).first;
		for (const std::string& Text : Item.Texts)
		{
			LayoutWidget* const Sample = Container ? LayoutWidget::Create(Item.Widget) : nullptr;
			if (Sample)
			{
				Sample->SetText("text", Text);
				Container->AppendWidget(Sample, true);
			}
		}
	}
}

void WidgetEditorScene::BuildTree()
{
	Tree = cocos2d::Node::create();
	addChild(Tree, 2);
	auto* const Drawing = cocos2d::DrawNode::create();
	Tree->addChild(Drawing);
	const float Top{ DesignHeight - 2 * Margin - ButtonHeight };
	Drawing->drawSolidRect(cocos2d::Vec2(0, BottomBarHeight), cocos2d::Vec2(TreeWidth, DesignHeight - TopBarHeight), cocos2d::Color4F(0.06f, 0.07f, 0.1f, 1.0f));
	Drawing->drawRect(cocos2d::Vec2(0, BottomBarHeight), cocos2d::Vec2(TreeWidth, DesignHeight - TopBarHeight), cocos2d::Color4F(0.3f, 0.34f, 0.45f, 1.0f));
	const viewmodel::WidgetEditSession& Active{ GetActive() };
	const int Visible{ static_cast<int>((Top - BottomBarHeight) / TreeRowHeight) };
	const model::ListWindow Shown{ model::ClipList(TreeScroll, static_cast<int>(Rows.Size()), Visible) };
	TreeScroll = Shown.First;
	for (int Slot = 0; Slot < Shown.Last - Shown.First; ++Slot)
	{
		const TreeRow& Row{ Rows[static_cast<size_t>(Slot + TreeScroll)] };
		const float Y{ Top - (Slot + 0.5f) * TreeRowHeight };
		const bool bMenuSelected{ InMenuMode(ActiveMenu) };
		const bool bSelected{ Row.File.empty() ? bMenuSelected && (Row.MenuItem == StyleRow ? ActiveMenu->IsStyleSelected() : ActiveMenu->HasSelection() && Row.MenuItem == ActiveMenu->GetSelected())
											   : !bMenuSelected && Row.File == ActiveFile && Row.Chain == ActiveChain && Row.Index == Active.GetSelected() };
		if (bSelected)
		{
			Drawing->drawSolidRect(cocos2d::Vec2(Margin / 2, Y - TreeRowHeight / 2), cocos2d::Vec2(TreeWidth, Y + TreeRowHeight / 2), cocos2d::Color4F(0.35f, 0.3f, 0.1f, 1.0f));
		}
		auto* const Text = widgets::CreateLabel(Row.Label, 11.0f);
		Text->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
		Text->setPosition(Margin + Row.Depth * TreeIndent, Y);
		Tree->addChild(Text);
	}
}

void WidgetEditorScene::ToggleImGui()
{
	if (ImGuiPanel.IsRunning())
	{
		ImGuiPanel.Stop();
	}
	else if (!ImGuiPanel.Start(this, [this]()
				 {
					 if (ViewIndex >= 0 && !InMenuMode(ActiveMenu) && DrawWidgetEditPanel(GetActive()))
					 {
						 Rebuild();
					 } }))
	{
		SetMessage("ImGui is not in this build (needs TANKS_ENABLE_DEBUG_TOOLS on Windows)");
		return;
	}
	Rebuild();
}

void WidgetEditorScene::BuildTopBar()
{
	TopBar = cocos2d::Node::create();
	addChild(TopBar, 0);
	auto* const Bars = cocos2d::DrawNode::create();
	TopBar->addChild(Bars);
	const cocos2d::Color4F BarFill(0.06f, 0.07f, 0.1f, 1.0f);
	const cocos2d::Color4F BarLine(0.3f, 0.34f, 0.45f, 1.0f);
	Bars->drawSolidRect(cocos2d::Vec2(0, DesignHeight - TopBarHeight), cocos2d::Vec2(DesignWidth, DesignHeight), BarFill);
	Bars->drawSolidRect(cocos2d::Vec2(0, 0), cocos2d::Vec2(DesignWidth, BottomBarHeight), BarFill);
	Bars->drawSolidRect(cocos2d::Vec2(DesignWidth - SidePanelWidth, BottomBarHeight), cocos2d::Vec2(DesignWidth, DesignHeight - TopBarHeight), BarFill);
	const cocos2d::Rect Area{ GetViewportArea() };
	Bars->drawRect(Area.origin, Area.origin + Area.size, BarLine);
	Bars->drawRect(cocos2d::Vec2(DesignWidth - SidePanelWidth, BottomBarHeight), cocos2d::Vec2(DesignWidth, DesignHeight - TopBarHeight), BarLine);
	float X{ Margin };
	const float Y{ DesignHeight - Margin - ButtonHeight };
	const auto AddButton = [&](const std::string& InText, const float InWidth, const TFunction<void(), UiCallbackInlineSize>& InAction)
	{
		auto* const Button = widgets::Button::create(InText, cocos2d::Size(InWidth, ButtonHeight), InAction);
		Button->setPosition(X + InWidth / 2, Y + ButtonHeight / 2);
		TopBar->addChild(Button);
		X += InWidth + 6.0f;
		return Button;
	};
	AddButton("<", StepButtonWidth, [this]()
		{ OpenView(ViewIndex - 1); });
	auto* const Title = widgets::CreateLabel(Views[static_cast<size_t>(ViewIndex)].Title + (IsAnyDirty() ? " *" : ""), 18.0f);
	Title->setPosition(X + 90.0f, Y + ButtonHeight / 2);
	TopBar->addChild(Title);
	X += 180.0f;
	AddButton(">", StepButtonWidth, [this]()
		{ OpenView(ViewIndex + 1); });
	X += 10.0f;
	const bool bMenuMode{ InMenuMode(ActiveMenu) };
	AddButton("Undo", 62.0f, [this, bMenuMode]()
		{ bMenuMode ? ActiveMenu->Undo() : GetActive().Undo(); Rebuild(); })
		->SetEnabled(bMenuMode ? ActiveMenu->CanUndo() : GetActive().CanUndo());
	AddButton("Redo", 62.0f, [this, bMenuMode]()
		{ bMenuMode ? ActiveMenu->Redo() : GetActive().Redo(); Rebuild(); })
		->SetEnabled(bMenuMode ? ActiveMenu->CanRedo() : GetActive().CanRedo());
	AddButton("-", StepButtonWidth, [this]()
		{ StepZoom(-1); });
	AddButton(std::to_string(static_cast<int>(std::lround(Zoom * 100.0f))) + "%", 56.0f, [this]()
		{ bFitZoom = true; Rebuild(); });
	AddButton("+", StepButtonWidth, [this]()
		{ StepZoom(1); });
	AddButton("Save", 64.0f, [this]()
		{ Save(); });
	AddButton(ImGuiPanel.IsRunning() ? "ImGui*" : "ImGui", 64.0f, [this]()
		{ ToggleImGui(); });
	AddButton("Views", 64.0f, [this]()
		{ ViewIndex = -1; Rebuild(); });
	if (!BackRoots.IsEmpty())
	{
		AddButton("Back", 64.0f, [this]()
			{ CloseChild(); });
	}
	Message = widgets::CreateLabel("", 14.0f);
	Message->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
	Message->setPosition(Margin, Margin / 2);
	TopBar->addChild(Message);
}

TArray<std::string> WidgetEditorScene::ChoicesFor(const viewmodel::MenuField InField) const
{
	if (InField == viewmodel::MenuField::Kind)
	{
		return { "choice", "toggle", "stepper", "slider" };
	}
	TSet<std::string> Found;
	const UiStyle& Style{ GameContext::Get<UiStyle>() };
	if (InField == viewmodel::MenuField::TextKey)
	{
		const TArray<std::string> Keys{ GameContext::Get<StringsManager>().GetAllKeys() };
		for (const std::string& Key : Keys)
		{
			Found.Insert(Key);
		}
	}
	const auto Collect = [&](const viewmodel::MenuDef& InMenu)
	{
		for (const viewmodel::MenuItemDef& Item : InMenu.Items)
		{
			switch (InField)
			{
			case viewmodel::MenuField::Value:
				Found.Insert(Item.ValueId);
				break;
			case viewmodel::MenuField::Action:
				Found.Insert(Item.Action);
				break;
			case viewmodel::MenuField::When:
			case viewmodel::MenuField::EnabledWhen:
				Found.Insert(Item.When);
				Found.Insert(Item.EnabledWhen);
				break;
			case viewmodel::MenuField::TextKey:
				Found.Insert(Item.TextKey);
				break;
			case viewmodel::MenuField::Kind:
				break;
			}
		}
	};
	for (const auto& Entry : Style.GetMenus())
	{
		Collect(Entry.Value);
	}
	if (ActiveMenu)
	{
		Collect(ActiveMenu->GetDef());
	}
	Found.Remove(std::string());
	return TArray<std::string>(Found.begin(), Found.end());
}

void WidgetEditorScene::BuildMenuItemPanel()
{
	const float Left{ DesignWidth - SidePanelWidth + 8.0f };
	float Y{ DesignHeight - 2 * Margin - ButtonHeight - RowHeight };
	viewmodel::MenuEditSession& Menu{ *ActiveMenu };
	const auto AddButton = [this](const std::string& InText, const float InX, const float InY, const float InWidth, const TFunction<void(), UiCallbackInlineSize>& InAction)
	{
		auto* const Button = widgets::Button::create(InText, cocos2d::Size(InWidth, ButtonHeight), InAction);
		Button->setPosition(InX + InWidth / 2, InY);
		SidePanel->addChild(Button);
		return Button;
	};
	const auto AddLabel = [this, Left](const std::string& InText, const float InY, const float InSize)
	{
		auto* const Label = widgets::CreateLabel(InText.size() > 22 ? InText.substr(0, 21) + "~" : InText, InSize);
		Label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
		Label->setPosition(Left, InY);
		SidePanel->addChild(Label);
	};
	if (Menu.IsStyleSelected())
	{
		AddLabel("menu: button size", Y, 14.0f);
		Y -= RowHeight * 1.5f;
		const std::string& Style{ Menu.GetDef().ButtonStyle };
		const bool bHasSpacing{ Style == "main" || Style == "settings" };
		for (const viewmodel::MenuMetric Metric : { viewmodel::MenuMetric::ButtonWidth, viewmodel::MenuMetric::ButtonHeight, viewmodel::MenuMetric::ButtonSpacing })
		{
			if (Metric == viewmodel::MenuMetric::ButtonSpacing && !bHasSpacing)
			{
				continue;
			}
			const char* const Name = Metric == viewmodel::MenuMetric::ButtonWidth ? "width" : Metric == viewmodel::MenuMetric::ButtonHeight ? "height"
																																			: "spacing";
			const float Value{ Menu.GetMetric(Metric) };
			AddLabel(std::string(Name) + ": " + (Value > 0.0f ? Short(Value) : std::string("style")), Y, 13.0f);
			AddButton("-", Left + SidePanelWidth - Margin - 2 * StepButtonWidth - 6.0f, Y, StepButtonWidth, [this, Metric]()
				{ ActiveMenu->NudgeMetric(Metric, -1); Rebuild(); });
			AddButton("+", Left + SidePanelWidth - Margin - StepButtonWidth, Y, StepButtonWidth, [this, Metric]()
				{ ActiveMenu->NudgeMetric(Metric, 1); Rebuild(); });
			Y -= RowHeight;
		}
		return;
	}
	AddLabel("menu item: " + Menu.GetDef().Items[static_cast<size_t>(Menu.GetSelected())].Id, Y, 14.0f);
	Y -= RowHeight * 1.5f;
	const float RightEdge{ Left + SidePanelWidth - Margin };
	for (const viewmodel::MenuField Field : viewmodel::MenuEditSession::GetFields())
	{
		const std::string Value{ Menu.GetValue(Field) };
		AddLabel(viewmodel::MenuEditSession::GetFieldName(Field) + ": " + (Value.empty() ? "-" : Value), Y, 13.0f);
		AddButton("<", RightEdge - 2 * StepButtonWidth - 6.0f, Y, StepButtonWidth, [this, Field]()
			{ ActiveMenu->Cycle(Field, -1, ChoicesFor(Field)); Rebuild(); });
		AddButton(">", RightEdge - StepButtonWidth, Y, StepButtonWidth, [this, Field]()
			{ ActiveMenu->Cycle(Field, 1, ChoicesFor(Field)); Rebuild(); });
		if (Field != viewmodel::MenuField::Kind)
		{
			AddButton("...", RightEdge - 2 * StepButtonWidth - 6.0f - StepButtonWidth - 6.0f, Y, StepButtonWidth, [this, Field]()
				{ OpenPicker(viewmodel::MenuEditSession::GetFieldName(Field), ActiveMenu->GetValue(Field), ChoicesFor(Field), Field == viewmodel::MenuField::TextKey,
					  [this, Field](const std::string& InValue)
					  { ActiveMenu->SetValue(Field, InValue); }); });
		}
		Y -= RowHeight;
		if (Field == viewmodel::MenuField::TextKey && !Value.empty())
		{
			AddLabel("= " + GameContext::Get<StringsManager>().GetString(Value), Y + RowHeight * 0.25f, 12.0f);
			Y -= RowHeight * 0.5f;
		}
	}
	const viewmodel::MenuItemDef& Item{ Menu.GetDef().Items[static_cast<size_t>(Menu.GetSelected())] };
	if (Item.Kind == "choice")
	{
		AddLabel(Item.OptionsSource.empty() ? "options: " + std::to_string(Item.Options.Size()) : "options from: " + Item.OptionsSource, Y, 13.0f);
		AddButton("Add", RightEdge - 2 * 52.0f - 6.0f, Y, 52.0f, [this]()
			{ OpenPicker("option to add", std::string(), AllStringKeys(), true, [this](const std::string& InValue)
				  { ActiveMenu->AddOption(InValue); }); });
		AddButton("Del", RightEdge - 52.0f, Y, 52.0f, [this]()
			{ ActiveMenu->RemoveLastOption(); Rebuild(); })
			->SetEnabled(!Item.Options.IsEmpty());
		Y -= RowHeight;
		const StringsManager& Strings{ GameContext::Get<StringsManager>() };
		for (const std::string& Option : Item.Options)
		{
			AddLabel("  " + Option + " = " + Strings.GetString(Option), Y + RowHeight * 0.25f, 12.0f);
			Y -= RowHeight * 0.5f;
		}
		Y -= RowHeight * 0.5f;
	}
	if (Item.Kind == "stepper" || Item.Kind == "slider")
	{
		for (const viewmodel::MenuNumber Number : { viewmodel::MenuNumber::Min, viewmodel::MenuNumber::Max, viewmodel::MenuNumber::Step })
		{
			const char* const Name = Number == viewmodel::MenuNumber::Min ? "min" : Number == viewmodel::MenuNumber::Max ? "max"
																														 : "step";
			AddLabel(std::string(Name) + ": " + Short(Menu.GetNumber(Number)), Y, 13.0f);
			AddButton("-", RightEdge - 2 * StepButtonWidth - 6.0f, Y, StepButtonWidth, [this, Number]()
				{ ActiveMenu->NudgeNumber(Number, -1); Rebuild(); });
			AddButton("+", RightEdge - StepButtonWidth, Y, StepButtonWidth, [this, Number]()
				{ ActiveMenu->NudgeNumber(Number, 1); Rebuild(); });
			Y -= RowHeight;
		}
	}
	AddLabel(std::string("debug: ") + (Menu.IsDebug() ? "yes" : "no"), Y, 13.0f);
	AddButton("Toggle", RightEdge - 70.0f, Y, 70.0f, [this]()
		{ ActiveMenu->ToggleDebug(); Rebuild(); });
	Y -= RowHeight * 1.5f;
	constexpr float ActionWidth{ 60.0f };
	AddButton("Up", Left, Y, ActionWidth, [this]()
		{ ActiveMenu->MoveSelected(-1); Rebuild(); })
		->SetEnabled(Menu.CanMove(-1));
	AddButton("Down", Left + ActionWidth + 6.0f, Y, ActionWidth, [this]()
		{ ActiveMenu->MoveSelected(1); Rebuild(); })
		->SetEnabled(Menu.CanMove(1));
	AddButton("Copy", Left + 2 * (ActionWidth + 6.0f), Y, ActionWidth, [this]()
		{ ActiveMenu->DuplicateSelected(); Rebuild(); });
	AddButton("Delete", Left + 3 * (ActionWidth + 6.0f), Y, ActionWidth, [this]()
		{ ActiveMenu->RemoveSelected(); Rebuild(); });
}

TArray<std::string> WidgetEditorScene::AllStringKeys() const
{
	return GameContext::Get<StringsManager>().GetAllKeys();
}

void WidgetEditorScene::OpenPicker(std::string_view InTitle, std::string_view InCurrent, const TArray<std::string>& InChoices, const bool bInPreview, const TFunction<void(const std::string&), UiCallbackInlineSize>& InApply)
{
	PickerTitle = InTitle;
	PickerCurrent = InCurrent;
	PickerApply = InApply;
	PickerEntries.Clear();
	PickerEntries.PushBack({ std::string(), "(none)" });
	const StringsManager& Strings{ GameContext::Get<StringsManager>() };
	for (const std::string& Choice : InChoices)
	{
		PickerEntries.PushBack({ Choice, bInPreview ? Strings.GetString(Choice) : std::string() });
	}
	const auto Found = std::find_if(PickerEntries.begin(), PickerEntries.end(), [&InCurrent](const auto& InEntry)
		{ return InEntry.first == InCurrent; });
	PickerScroll = model::ClampScroll(static_cast<int>(Found - PickerEntries.begin()) - PickerRows / 2, static_cast<int>(PickerEntries.Size()), PickerRows);
	BuildPicker();
}

void WidgetEditorScene::ClosePicker()
{
	if (PickerNode)
	{
		PickerNode->removeFromParent();
		PickerNode = nullptr;
	}
}

void WidgetEditorScene::BuildPicker()
{
	ClosePicker();
	PickerNode = cocos2d::Node::create();
	addChild(PickerNode, 10);
	auto* const Drawing = cocos2d::DrawNode::create();
	PickerNode->addChild(Drawing);
	const float Left{ (DesignWidth - PickerWidth) / 2 };
	const float Top{ DesignHeight - Margin * 2 };
	const float Height{ PickerTitleHeight + PickerRows * PickerRowHeight };
	Drawing->drawSolidRect(cocos2d::Vec2(0, 0), cocos2d::Vec2(DesignWidth, DesignHeight), cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.6f));
	Drawing->drawSolidRect(cocos2d::Vec2(Left, Top - Height), cocos2d::Vec2(Left + PickerWidth, Top), cocos2d::Color4F(0.08f, 0.09f, 0.13f, 1.0f));
	Drawing->drawRect(cocos2d::Vec2(Left, Top - Height), cocos2d::Vec2(Left + PickerWidth, Top), cocos2d::Color4F(0.4f, 0.45f, 0.6f, 1.0f));
	const auto AddText = [this](const std::string& InText, const float InX, const float InY, const float InSize)
	{
		auto* const Label = widgets::CreateLabel(InText, InSize);
		Label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
		Label->setPosition(InX, InY);
		PickerNode->addChild(Label);
	};
	AddText("Pick " + PickerTitle + " (wheel scrolls, click outside cancels)", Left + 8.0f, Top - PickerTitleHeight / 2, 13.0f);
	const std::string& Current{ PickerCurrent };
	const model::ListWindow Shown{ model::ClipList(PickerScroll, static_cast<int>(PickerEntries.Size()), PickerRows) };
	for (int Slot = 0; Slot < Shown.Last - Shown.First; ++Slot)
	{
		const auto& Entry{ PickerEntries[static_cast<size_t>(Slot + PickerScroll)] };
		const float Y{ Top - PickerTitleHeight - (Slot + 0.5f) * PickerRowHeight };
		if (Entry.first == Current)
		{
			Drawing->drawSolidRect(cocos2d::Vec2(Left + 2.0f, Y - PickerRowHeight / 2), cocos2d::Vec2(Left + PickerWidth - 2.0f, Y + PickerRowHeight / 2), cocos2d::Color4F(0.35f, 0.3f, 0.1f, 1.0f));
		}
		AddText(Entry.first.empty() ? Entry.second : Entry.first, Left + 8.0f, Y, 12.0f);
		if (!Entry.first.empty() && !Entry.second.empty())
		{
			AddText(Entry.second.size() > 42 ? Entry.second.substr(0, 41) + "~" : Entry.second, Left + 250.0f, Y, 12.0f);
		}
	}
	auto* const Touch = cocos2d::EventListenerTouchOneByOne::create();
	Touch->setSwallowTouches(true);
	Touch->onTouchBegan = [this](cocos2d::Touch* const InTouch, cocos2d::Event*)
	{ return PickInPicker(InTouch->getLocation()); };
	_eventDispatcher->addEventListenerWithSceneGraphPriority(Touch, PickerNode);
}

bool WidgetEditorScene::PickInPicker(const cocos2d::Vec2& InPoint)
{
	const float Left{ (DesignWidth - PickerWidth) / 2 };
	const float Top{ DesignHeight - Margin * 2 };
	const float RowsTop{ Top - PickerTitleHeight };
	const int Slot{ static_cast<int>((RowsTop - InPoint.y) / PickerRowHeight) + PickerScroll };
	const bool bInside{ InPoint.x >= Left && InPoint.x <= Left + PickerWidth && InPoint.y < RowsTop && InPoint.y > RowsTop - PickerRows * PickerRowHeight };
	if (bInside && Slot >= 0 && Slot < static_cast<int>(PickerEntries.Size()))
	{
		const std::string Picked{ PickerEntries[static_cast<size_t>(Slot)].first };
		const TFunction<void(const std::string&), UiCallbackInlineSize> Apply{ PickerApply };
		ClosePicker();
		Apply(Picked);
		Rebuild();
		return true;
	}
	else if (bInside)
	{
		return true;
	}
	ClosePicker();
	Rebuild();
	return true;
}

void WidgetEditorScene::BuildSidePanel()
{
	SidePanel = cocos2d::Node::create();
	addChild(SidePanel, 2);
	if (InMenuMode(ActiveMenu))
	{
		BuildMenuItemPanel();
		return;
	}
	const float Left{ DesignWidth - SidePanelWidth + 8.0f };
	float Y{ DesignHeight - 2 * Margin - ButtonHeight - RowHeight };
	viewmodel::WidgetEditSession& Active{ GetActive() };
	const auto AddButton = [this](const std::string& InText, const float InX, const float InY, const float InWidth, const TFunction<void(), UiCallbackInlineSize>& InAction)
	{
		auto* const Button = widgets::Button::create(InText, cocos2d::Size(InWidth, ButtonHeight), InAction);
		Button->setPosition(InX + InWidth / 2, InY);
		SidePanel->addChild(Button);
	};
	if (Active.GetSelected() != viewmodel::WidgetEditSession::WidgetSelected && Active.GetDef().Rules.Kind != model::LayoutKind::Anchor)
	{
		auto* const Placed = widgets::CreateLabel("placed by its panel's layout; offset nudges", 12.0f);
		Placed->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
		Placed->setPosition(Left, Y - RowHeight * 0.7f);
		SidePanel->addChild(Placed);
	}
	auto* const Name = widgets::CreateLabel(ActiveFile + ": " + Active.GetSelectedName(), 14.0f);
	Name->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
	Name->setPosition(Left, Y);
	SidePanel->addChild(Name);
	Y -= RowHeight * 1.5f;
	// the widget file the selection belongs to or places: it can be edited on its own
	const int Selected{ Active.GetSelected() };
	std::string Nested{ ActiveFile };
	if (Selected != viewmodel::WidgetEditSession::WidgetSelected && Active.GetDef().Children[static_cast<size_t>(Selected)].Part == viewmodel::WidgetPart::Widget)
	{
		Nested = Active.GetDef().Children[static_cast<size_t>(Selected)].Widget;
	}
	if (Nested != NameOfFile(Files[static_cast<size_t>(RootIndex)]))
	{
		AddButton("Open " + Nested, Left, Y, SidePanelWidth - Margin, [this, Nested]()
			{ OpenChild(Nested); });
		Y -= RowHeight * 1.2f;
	}
	if (Active.HasTextKey())
	{
		const std::string Key{ Active.GetTextKey() };
		auto* const KeyLabel = widgets::CreateLabel("text key: " + (Key.empty() ? std::string("-") : Key.size() > 20 ? Key.substr(0, 19) + "~"
																													 : Key),
			13.0f);
		KeyLabel->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
		KeyLabel->setPosition(Left, Y);
		SidePanel->addChild(KeyLabel);
		FPersistentString KeyCopy{ FPersistentString::Find(Key) };
		AddButton("...", Left + SidePanelWidth - Margin - 2 * StepButtonWidth - 6.0f, Y, StepButtonWidth, [this, KeyCopy]()
			{ OpenPicker("text key", KeyCopy.View(), AllStringKeys(), true,
				  [this](const std::string& InValue)
				  {
					  GetActive().SetTextKey(InValue);
				  }); });
		AddButton("x", Left + SidePanelWidth - Margin - StepButtonWidth, Y, StepButtonWidth,
			[this]()
			{
				GetActive().SetTextKey(std::string());
				Rebuild();
			});
		Y -= RowHeight * 0.6f;
		if (!Key.empty())
		{
			auto* const Preview = widgets::CreateLabel("= " + GameContext::Get<StringsManager>().GetString(Key), 12.0f);
			Preview->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
			Preview->setPosition(Left, Y);
			SidePanel->addChild(Preview);
		}
		Y -= RowHeight;
	}
	for (const viewmodel::EditProperty Property : viewmodel::WidgetEditSession::GetProperties())
	{
		if (!Active.IsApplicable(Property))
		{
			continue;
		}
		auto* const Label = widgets::CreateLabel(viewmodel::WidgetEditSession::GetPropertyName(Property) + ": " + Short(Active.GetValue(Property)), 14.0f);
		Label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
		Label->setPosition(Left, Y);
		SidePanel->addChild(Label);
		AddButton("-", Left + SidePanelWidth - Margin - 2 * StepButtonWidth - 6.0f, Y, StepButtonWidth, [this, Property]()
			{ GetActive().Nudge(Property, -1); Rebuild(); });
		AddButton("+", Left + SidePanelWidth - Margin - StepButtonWidth, Y, StepButtonWidth, [this, Property]()
			{ GetActive().Nudge(Property, 1); Rebuild(); });
		Y -= PanelRowHeight;
	}
	for (const viewmodel::EditChoice Choice : viewmodel::WidgetEditSession::GetChoices())
	{
		if (!Active.IsChoiceApplicable(Choice))
		{
			continue;
		}
		auto* const Label = widgets::CreateLabel(viewmodel::WidgetEditSession::GetChoiceName(Choice) + ": " + Active.GetChoiceValue(Choice), 14.0f);
		Label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
		Label->setPosition(Left, Y);
		SidePanel->addChild(Label);
		AddButton("<", Left + SidePanelWidth - Margin - 2 * StepButtonWidth - 6.0f, Y, StepButtonWidth, [this, Choice]()
			{ GetActive().CycleChoice(Choice, -1); Rebuild(); });
		AddButton(">", Left + SidePanelWidth - Margin - StepButtonWidth, Y, StepButtonWidth, [this, Choice]()
			{ GetActive().CycleChoice(Choice, 1); Rebuild(); });
		Y -= PanelRowHeight;
	}
}

LayoutWidget* WidgetEditorScene::FindOwner(const TArray<std::string>& InChain) const
{
	LayoutWidget* Owner{ Picture };
	for (const std::string& Id : InChain)
	{
		Owner = Owner ? Owner->FindWidget(Id) : nullptr;
	}
	return Owner;
}

void WidgetEditorScene::DrawSelection()
{
	if (!Selection)
	{
		return;
	}
	if (ActiveMenu && ActiveMenu->IsStyleSelected())
	{
		for (const cocos2d::Node* const Current : MenuButtons)
		{
			if (Current)
			{
				const cocos2d::Rect Box{ OwnBox(Current) };
				Selection->drawRect(Box.origin, Box.origin + Box.size, cocos2d::Color4F(1.0f, 0.8f, 0.2f, 1.0f));
			}
		}
		return;
	}
	if (ActiveMenu && ActiveMenu->HasSelection())
	{
		const size_t Index{ static_cast<size_t>(ActiveMenu->GetSelected()) };
		if (Index < MenuButtons.Size() && MenuButtons[Index])
		{
			const cocos2d::Rect Box{ OwnBox(MenuButtons[Index]) };
			Selection->drawRect(Box.origin, Box.origin + Box.size, cocos2d::Color4F(1.0f, 0.8f, 0.2f, 1.0f));
		}
		return;
	}
	const LayoutWidget* const Owner = FindOwner(ActiveChain);
	if (!Owner)
	{
		return;
	}
	const viewmodel::WidgetEditSession& Active{ GetActive() };
	cocos2d::Rect Box{ OwnBox(Owner) };
	if (Active.GetSelected() != viewmodel::WidgetEditSession::WidgetSelected)
	{
		const viewmodel::WidgetChildDef& Child{ Active.GetDef().Children[static_cast<size_t>(Active.GetSelected())] };
		const cocos2d::Node* const Part = Child.Id.empty() ? nullptr : Owner->FindPart(Child.Id);
		if (Part)
		{
			Box = Child.Part == viewmodel::WidgetPart::Widget ? OwnBox(Part) : WorldBox(Part);
		}
	}
	Selection->drawRect(Box.origin, Box.origin + Box.size, cocos2d::Color4F(1.0f, 0.8f, 0.2f, 1.0f));
}

bool WidgetEditorScene::PickIn(LayoutWidget* const InOwner, const std::string& InFile, const TArray<std::string>& InChain, const cocos2d::Vec2& InPoint, TreeRow& OutRow) const
{
	auto* const Found = Sessions.Find(InFile);
	if (!Found)
	{
		return false;
	}
	const TArray<viewmodel::WidgetChildDef>& Children{ (*Found)->GetDef().Children };
	for (int Index = static_cast<int>(Children.Size()) - 1; Index >= 0; --Index)
	{
		const viewmodel::WidgetChildDef& Child{ Children[static_cast<size_t>(Index)] };
		if (Child.Id.empty())
		{
			continue;
		}
		if (Child.Part == viewmodel::WidgetPart::Widget)
		{
			TArray<std::string> Deeper{ InChain };
			Deeper.PushBack(Child.Id);
			LayoutWidget* const Sub = InOwner->FindWidget(Child.Id);
			if (Sub && PickIn(Sub, Child.Widget, Deeper, InPoint, OutRow))
			{
				return true;
			}
		}
		const cocos2d::Node* const Part = InOwner->FindPart(Child.Id);
		if (Part && Part->isVisible() && WorldBox(Part).containsPoint(InPoint))
		{
			OutRow = { InFile, Index, 0, "", InChain };
			return true;
		}
	}
	return false;
}

bool WidgetEditorScene::SelectTreeLine(const int InLine)
{
	if (InLine < 0 || InLine >= static_cast<int>(Rows.Size()))
	{
		return false;
	}
	SelectRow(Rows[static_cast<size_t>(InLine)]);
	return true;
}

void WidgetEditorScene::SelectRow(const TreeRow& InRow)
{
	if (InRow.File.empty())
	{
		if (ActiveMenu && InRow.MenuItem == StyleRow)
		{
			ActiveMenu->SelectStyle();
			Rebuild();
		}
		else if (ActiveMenu && InRow.MenuItem >= 0)
		{
			ActiveMenu->Select(InRow.MenuItem);
			Rebuild();
		}
		return;
	}
	if (ActiveMenu)
	{
		ActiveMenu->Select(viewmodel::MenuEditSession::NoneSelected);
	}
	ActiveFile = InRow.File;
	ActiveChain = InRow.Chain;
	GetActive().Select(InRow.Index);
	Rebuild();
}

bool WidgetEditorScene::PickAt(const cocos2d::Vec2& InPoint)
{
	if (ViewIndex < 0)
	{
		for (size_t Index = 0; Index < Cards.Size(); ++Index)
		{
			if (Cards[Index].containsPoint(InPoint))
			{
				OpenView(static_cast<int>(Index));
				return true;
			}
		}
		return false;
	}
	if (InPoint.x < TreeWidth)
	{
		const float Top{ DesignHeight - 2 * Margin - ButtonHeight };
		const int Slot{ static_cast<int>((Top - InPoint.y) / TreeRowHeight) + TreeScroll };
		if (InPoint.y < Top && Slot >= 0 && Slot < static_cast<int>(Rows.Size()))
		{
			SelectRow(Rows[static_cast<size_t>(Slot)]);
			return true;
		}
		return false;
	}
	if (!Picture || !GetViewportArea().containsPoint(InPoint))
	{
		return false;
	}
	TreeRow Hit;
	const std::string RootFile{ NameOfFile(Files[static_cast<size_t>(RootIndex)]) };
	if (PickIn(Picture, RootFile, {}, InPoint, Hit))
	{
		SelectRow(Hit);
		return true;
	}
	if (OwnBox(Picture).containsPoint(InPoint))
	{
		SelectRow({ RootFile, viewmodel::WidgetEditSession::WidgetSelected, 0, "", {} });
		return true;
	}
	return false;
}

void WidgetEditorScene::SetMessage(const std::string& InText)
{
	if (Message)
	{
		Message->setString(InText);
	}
}

void WidgetEditorScene::Save()
{
	const std::string Root{ GameContext::Get<UiStyle>().GetEditor().DevResourcesRoot };
	if (!bHasDebugTools || Root.empty() || !std::filesystem::is_directory(Root))
	{
		SetMessage("No source folder (dev_resources_root): not saved");
		return;
	}
	std::string Saved;
	for (const auto& Entry : Sessions)
	{
		if (!Entry.Value->IsDirty())
		{
			continue;
		}
		const auto File = std::find_if(Files.begin(), Files.end(), [&](const config_refs::GroupEntry& InFile)
			{ return NameOfFile(InFile) == Entry.Key.View(); });
		if (File == Files.end())
		{
			continue;
		}
		if (!WriteConfig(Root, File->Path, Entry.Value->GetSavedText(), Entry.Value->ToText()))
		{
			SetMessage("Could not write " + File->Path);
			return;
		}
		Entry.Value->MarkSaved();
		Saved += std::string(Saved.empty() ? "" : ", ") + std::string(Entry.Key.View());
	}
	for (const config_refs::GroupEntry& Entry : config_refs::ListGroupEntries(ids::config_groups::Menus))
	{
		const std::string Name{ Entry.Id.substr(ids::config_groups::Menus.size()) };
		auto* const Found = MenuSessions.Find(Name);
		if (!Found || !(*Found)->IsDirty())
		{
			continue;
		}
		if (!WriteConfig(Root, Entry.Path, (*Found)->GetSavedText(), (*Found)->ToText()))
		{
			SetMessage("Could not write " + Entry.Path);
			return;
		}
		(*Found)->MarkSaved();
		GameContext::Get<UiStyle>().ReplaceMenu((*Found)->GetDef());
		Saved += (Saved.empty() ? "" : ", ") + Name;
	}
	Rebuild();
	SetMessage(Saved.empty() ? "Nothing to save" : "Saved " + Saved);
}

} // namespace game::view::cocos
