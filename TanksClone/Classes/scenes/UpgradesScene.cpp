#include "scenes/UpgradesScene.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "core/BuildInfo.h"
#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/objects/TankLoader.h"
#include "model/base/Log.h"
#include "model/editor/EditorLibrary.h"
#include "model/base/NodeNavigator.h"
#include "scenes/MenuScene.h"
#include "scenes/SceneUtils.h"
#include "scenes/WidgetEditorScene.h"
#include "services/DevFiles.h"
#include "services/AudioManager.h"
#include "services/InputManager.h"
#include "services/ConfigRefs.h"
#include "services/ProfileManager.h"
#include "services/ResourceManager.h"
#include "view/cocos/FrameLookup.h"
#include "services/StringsManager.h"
#include "services/UiStyle.h"
#include "services/UpgradeManager.h"
#include "ui/ActionListener.h"
#include "ui/CocosConvert.h"
#include "ui/LayoutWidget.h"
#include "ui/WidgetFactory.h"
#include "ui/Widgets.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{

namespace
{
	constexpr float FullTurn{ 6.2831853f };
	constexpr float ArcPieceAngle{ 0.08f };
	constexpr int CircleSegments{ 40 };
	constexpr uint8_t LockedOpacity{ 110 };
	constexpr float DashLength{ 8.0f };
	/** The mouse moves this far before a press becomes a drag. */
	constexpr float DragStart{ 6.0f };
	constexpr int IconColumns{ 6 };
	constexpr float IconCell{ 84.0f };
	constexpr float IconSize{ 56.0f };
	constexpr float DashGap{ 6.0f };
	constexpr float LockBodyWidth{ 14.0f };
	constexpr float LockBodyHeight{ 10.0f };
	constexpr float LockShackleRadius{ 4.5f };
	constexpr float LockOffsetShare{ 0.62f };

	const viewmodel::UpgradesLayout& Layout()
	{
		return GameContext::Get<UiStyle>().GetMenu().Upgrades;
	}

	std::string Text(const std::string& InId)
	{
		return GameContext::Get<StringsManager>().GetString(InId);
	}

	UpgradeManager& Shop()
	{
		return GameContext::Get<UpgradeManager>();
	}

	cocos2d::Color4F ToFill(const model::Color& InColor)
	{
		return cocos2d::Color4F(ToCocos3B(InColor));
	}

	void DrawArc(cocos2d::DrawNode* const InNode, const float InRadius, const float InFrom, const float InTo, const float InWidth, const model::Color& InColor)
	{
		const int Pieces{ std::max(1, static_cast<int>((InTo - InFrom) / ArcPieceAngle)) };
		for (int Piece = 0; Piece < Pieces; ++Piece)
		{
			const float A{ InFrom + (InTo - InFrom) * Piece / Pieces };
			const float B{ InFrom + (InTo - InFrom) * (Piece + 1) / Pieces };
			InNode->drawSegment(cocos2d::Vec2(std::sin(A), std::cos(A)) * InRadius, cocos2d::Vec2(std::sin(B), std::cos(B)) * InRadius, InWidth / 2, ToFill(InColor));
		}
	}

	void DrawRing(cocos2d::DrawNode* const InNode, const int InLevel, const int InMaxLevel)
	{
		const float Radius{ Layout().NodeSize / 2 + Layout().RingGap + Layout().RingWidth / 2 };
		const float Segment{ FullTurn / std::max(InMaxLevel, 1) };
		const float Gap{ InMaxLevel > 1 ? Layout().RingSegmentGap : 0.0f };
		for (int Index = 0; Index < InMaxLevel; ++Index)
		{
			DrawArc(InNode, Radius, Index * Segment + Gap / 2, (Index + 1) * Segment - Gap / 2, Layout().RingWidth,
				Index < InLevel ? Layout().RingFull : Layout().RingEmpty);
		}
	}

	void DrawDisc(cocos2d::DrawNode* const InNode, const model::Color& InEdge)
	{
		const float Radius{ Layout().NodeSize / 2 };
		InNode->drawSolidCircle(cocos2d::Vec2::ZERO, Radius, 0.0f, CircleSegments, ToFill(InEdge));
		InNode->drawSolidCircle(cocos2d::Vec2::ZERO, Radius - Layout().LinkWidth, 0.0f, CircleSegments, ToFill(Layout().NodeFill));
	}

	void DrawDashedLine(cocos2d::DrawNode* const InNode, const cocos2d::Vec2& InFrom, const cocos2d::Vec2& InTo, const model::Color& InColor)
	{
		const cocos2d::Vec2 Direction{ (InTo - InFrom).getNormalized() };
		const float Length{ InFrom.distance(InTo) };
		for (float Start = 0.0f; Start < Length; Start += DashLength + DashGap)
		{
			InNode->drawSegment(InFrom + Direction * Start, InFrom + Direction * std::min(Start + DashLength, Length), Layout().LinkWidth / 2, ToFill(InColor));
		}
	}

	void DrawLock(cocos2d::DrawNode* const InNode)
	{
		const float Offset{ Layout().NodeSize / 2 * LockOffsetShare };
		const cocos2d::Vec2 Center(Offset, -Offset);
		const cocos2d::Vec2 Half(LockBodyWidth / 2, LockBodyHeight / 2);
		const model::Color& Color{ Layout().NodeReady };
		InNode->drawCircle(Center + cocos2d::Vec2(0.0f, Half.y), LockShackleRadius, 0.0f, CircleSegments, false, ToFill(Color));
		InNode->drawSolidRect(Center - Half, Center + Half, ToFill(Color));
	}
}

cocos2d::Scene* UpgradesScene::CreateScene()
{
	return UpgradesScene::create();
}

bool UpgradesScene::init()
{
	if (!Scene::init())
	{
		return false;
	}
	Branches = Layout().Branches;
	SavedBranches = Branches;
	// a guest who has the seat but no tank yet has no profile to pick
	if (GameContext::Get<InputManager>().IsSlotTaken(1))
	{
		GameContext::Get<ProfileManager>().EnsureSeatProfile(1);
	}
	BuildWeaponTabs();
	SelectedWeapon = WeaponTabs.IsEmpty() ? std::string() : WeaponTabs.Front().Branch;
	BuildBlueprint();
	BuildTree();
	BuildTabs();
	BuildPanel();
	AddInput();
	Refresh();
	return true;
}

void UpgradesScene::BuildBlueprint()
{
	LayoutWidget* const Blueprint = WidgetFactory::Create(ids::widgets::UpgradeBlueprint);
	Blueprint->setPosition(DesignWidth / 2, DesignHeight / 2);
	addChild(Blueprint);
	addChild(widgets::CreateControlHints(true), 50);
	BoxTitle = Blueprint->FindWidget("box_title");
}

UpgradesScene::NodeView UpgradesScene::CreateNodeView(const std::string& InIcon, const std::string& InNameKey, const cocos2d::Vec2& InPosition)
{
	NodeView View;
	View.Root = WidgetFactory::Create(ids::widgets::UpgradeNode);
	const float Outer{ (Layout().NodeSize / 2 + Layout().RingGap + Layout().RingWidth) * 2 };
	View.Root->SetFixedSize(cocos2d::Size(Outer, Outer));
	View.Root->setPosition(InPosition);
	View.Root->setCascadeOpacityEnabled(true);
	addChild(View.Root, 3);

	View.Frame = cocos2d::DrawNode::create();
	View.Root->FindPart("shape")->addChild(View.Frame);
	View.Root->SetIconFrame("icon", InIcon);
	View.Root->FindWidget("caption")->SetText("text", Text(InNameKey));
	return View;
}

void UpgradesScene::BuildTree()
{
	for (const UpgradeDef& Upgrade : Shop().GetUpgrades())
	{
		Placed.PushBack({ Upgrade.Id, Upgrade.Branch, Upgrade.Step, Upgrade.Requires });
	}
	Tree.SetBranches(Branches);
	for (const FPersistentString Id : Tree.Build(Placed))
	{
		model::Log::Info("Upgrades: %s has no branch on the tree screen", std::string(Id.View()).c_str());
	}

	Links = cocos2d::DrawNode::create();
	addChild(Links, 2);
	TabLinks = cocos2d::DrawNode::create();
	addChild(TabLinks, 2);
	FocusRing = cocos2d::DrawNode::create();
	addChild(FocusRing, 4);

	for (int Index = 0; Index < Tree.GetNodeCount(); ++Index)
	{
		const UpgradeDef* Upgrade{ nullptr };
		for (const UpgradeDef& Candidate : Shop().GetUpgrades())
		{
			if (Candidate.Id == Tree.GetId(Index))
			{
				Upgrade = &Candidate;
			}
		}
		Upgrades.PushBack(Upgrade);
		Views.PushBack(CreateNodeView(std::string(Upgrade->Icon.View()), std::string(Upgrade->NameKey.View()), ToCocos(Tree.GetPosition(Index))));
	}
}

void UpgradesScene::BuildWeaponTabs()
{
	const ConfigReader& Reader{ GameContext::Get<ConfigReader>() };
	const TankDef Player{ TankLoader::ReadTank(Reader.GetConfig(config_refs::ResolveId(ids::configs::PlayerTank))) };
	for (const WeaponDef& Weapon : Player.Weapons)
	{
		const auto& Branches{ Layout().Branches };
		const bool bHasBranch = std::any_of(Branches.begin(), Branches.end(), [&Weapon](const model::UpgradeBranch& InBranch)
			{ return InBranch.Id == Weapon.Id.View(); });
		if (bHasBranch)
		{
			WeaponTabs.PushBack({ std::string(Weapon.Id.View()), std::string(Weapon.NameKey.View()), std::string(Weapon.Icon.View()) });
		}
	}
}

void UpgradesScene::BuildTabs()
{
	for (const viewmodel::UpgradeWeaponTab& Tab : WeaponTabs)
	{
		model::Vec2f Position;
		for (const model::UpgradeBranch& Branch : Layout().Branches)
		{
			if (Branch.Id == Tab.Branch)
			{
				Position = Branch.Origin;
			}
		}
		NodeView View{ CreateNodeView(Tab.Icon, Tab.NameKey, ToCocos(Position)) };
		View.Root->SetPartVisible("badge", false);
		TabHomes.PushBack(ToCocos(Position));
		Tabs.PushBack(View);
	}
	for (int Tab = 0; Tab < static_cast<int>(Tabs.Size()); ++Tab)
	{
		Tabs[Tab].Root->setPosition(GetTabTarget(Tab));
		Tabs[Tab].Root->setScale(WeaponTabs[Tab].Branch == SelectedWeapon ? 1.0f : 0.0f);
	}
}

cocos2d::Vec2 UpgradesScene::GetTabTarget(const int InTab) const
{
	return bWeaponsOpen ? TabHomes[InTab] : ToCocos(Layout().TurretPoint);
}

void UpgradesScene::SetWeaponsOpen(const bool bInOpen)
{
	bWeaponsOpen = bInOpen;
	const float Seconds{ Layout().WeaponsOpenSeconds };
	WeaponsMoveLeft = Seconds + Layout().WeaponsStaggerSeconds * static_cast<float>(Tabs.Size());
	scheduleUpdate();
	for (int Tab = 0; Tab < static_cast<int>(Tabs.Size()); ++Tab)
	{
		cocos2d::Node* const Root = Tabs[Tab].Root;
		const bool bSelected{ WeaponTabs[Tab].Branch == SelectedWeapon };
		Root->stopAllActions();
		Root->setLocalZOrder(bSelected ? 3 : 2);
		cocos2d::FiniteTimeAction* const Move = bInOpen
													? static_cast<cocos2d::FiniteTimeAction*>(cocos2d::EaseBackOut::create(cocos2d::MoveTo::create(Seconds, GetTabTarget(Tab))))
													: static_cast<cocos2d::FiniteTimeAction*>(cocos2d::EaseSineIn::create(cocos2d::MoveTo::create(Seconds, GetTabTarget(Tab))));
		Root->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(Layout().WeaponsStaggerSeconds * Tab),
			cocos2d::Spawn::create(Move, cocos2d::ScaleTo::create(Seconds, bInOpen || bSelected ? 1.0f : 0.0f), nullptr), nullptr));
	}
	Refresh();
}

void UpgradesScene::BuildPanel()
{
	LayoutWidget* const Panel = WidgetFactory::Create(ids::widgets::UpgradePanel);
	Panel->SetFixedSize(cocos2d::Size(Layout().PanelWidth, DesignHeight));
	Panel->setPosition(Layout().PanelX + Layout().PanelWidth / 2, DesignHeight / 2);
	addChild(Panel);
	Texts = Panel->FindWidget("texts");
	Texts->SetFixedSize(cocos2d::Size(Layout().PanelWidth, 0.0f));
	Texts->SetText("title", Text("UPGRADES_TITLE"));

	const cocos2d::Size ButtonSize{ widgets::ScaleUi(cocos2d::Size(Layout().ButtonWidth, Layout().ButtonHeight)) };
	Buy = widgets::Button::create(Text("UPGRADE_BUY"), ButtonSize, [this]()
		{ Confirm(); });
	auto Back = widgets::Button::create(Text("MENU_BACK"), ButtonSize, [this]()
		{ Leave(); });
	LayoutWidget* const Buttons = Panel->FindWidget("buttons");
	if (GameContext::Get<ProfileManager>().GetProfileCount() > 1)
	{
		ProfilePick = widgets::Button::create(std::string(), ButtonSize, [this]()
			{ CycleProfile(1); });
		Buttons->AppendNode(ProfilePick);
		widgets::SetTabsHint(true);
	}
	Buttons->AppendNode(Buy);
	Buttons->AppendNode(Back);
	PanelButtons = Buttons;
}

void UpgradesScene::AddInput()
{
	AddActionHandler(this, [this](const model::InputAction InAction)
		{
		switch (InAction)
		{
			case model::InputAction::UiUp:
				Move(model::Vec2f(0.0f, 1.0f));
				break;
			case model::InputAction::UiDown:
				Move(model::Vec2f(0.0f, -1.0f));
				break;
			case model::InputAction::UiLeft:
				Move(model::Vec2f(-1.0f, 0.0f));
				break;
			case model::InputAction::UiRight:
				Move(model::Vec2f(1.0f, 0.0f));
				break;
			case model::InputAction::UiConfirm:
				Confirm();
				break;
			case model::InputAction::PrevTab:
				CycleProfile(-1);
				break;
			case model::InputAction::NextTab:
				CycleProfile(1);
				break;
			default:
				break;
		} });
	widgets::AddBackKeyHandler(this, [this]()
		{ Leave(); });

	auto Touch{ cocos2d::EventListenerTouchOneByOne::create() };
	Touch->onTouchBegan = [this](cocos2d::Touch* const InTouch, cocos2d::Event*)
	{
		const cocos2d::Vec2 Point{ convertToNodeSpace(InTouch->getLocation()) };
		if (IconPicker)
		{
			PickIcon(Point);
			Dragged = Handle();
			Pressed = -1;
			return true;
		}
		const int Index{ FindNodeAt(Point) };
		if (!bEditingLayout)
		{
			Click(Index);
			return Index >= 0;
		}
		// the layout editor: a drag moves what was pressed, a press without one clicks it as in the shop
		Dragged = FindHandle(Point);
		Pressed = Index;
		PressPoint = Point;
		bDragging = false;
		return Index >= 0 || Dragged.Branch >= 0;
	};
	Touch->onTouchMoved = [this](cocos2d::Touch* const InTouch, cocos2d::Event*)
	{
		if (bEditingLayout)
		{
			const cocos2d::Vec2 Point{ convertToNodeSpace(InTouch->getLocation()) };
			bDragging = bDragging || Point.distance(PressPoint) > DragStart;
			if (bDragging)
			{
				DragHandle(Point);
			}
		}
	};
	Touch->onTouchEnded = [this](cocos2d::Touch*, cocos2d::Event*)
	{
		if (bEditingLayout && !bDragging)
		{
			Click(Pressed);
		}
	};
	getEventDispatcher()->addEventListenerWithSceneGraphPriority(Touch, this);
}

void UpgradesScene::Click(const int InIndex)
{
	if (InIndex < 0)
	{
		return;
	}
	if (InIndex == Focused)
	{
		Confirm();
		return;
	}
	SetFocus(InIndex);
	if (IsTab(InIndex))
	{
		SetWeaponsOpen(false);
	}
}

void UpgradesScene::Refresh()
{
	Links->clear();
	DrawTabLinks();
	for (int Tab = 0; Tab < static_cast<int>(Tabs.Size()); ++Tab)
	{
		RefreshTab(Tab);
	}
	for (int Index = 0; Index < Tree.GetNodeCount(); ++Index)
	{
		RefreshNode(Index);
	}
	for (const viewmodel::UpgradeWeaponTab& Tab : WeaponTabs)
	{
		if (Tab.Branch == SelectedWeapon)
		{
			BoxTitle->SetText("text", Text(Tab.NameKey));
		}
	}
	if (ProfilePick)
	{
		std::string Name{ Text("COOP_PROFILE") };
		if (const std::size_t At = Name.find("{0}"); At != std::string::npos)
		{
			Name.replace(At, 3, Buyer().Name);
		}
		ProfilePick->SetText(Name);
	}
	Texts->SetText("coins", Text("UPGRADES_COINS") + ": " + std::to_string(GameContext::Get<ProfileManager>().GetOwner().Coins));
	SetFocus(Focused);
	DrawHandles();
}

void UpgradesScene::RefreshNode(const int InIndex)
{
	const UpgradeDef& Upgrade{ *Upgrades[InIndex] };
	NodeView& View{ Views[InIndex] };
	const bool bShown{ IsShown(InIndex) };
	View.Root->setVisible(bShown);
	if (!bShown)
	{
		return;
	}

	const int CurrentLevel{ Shop().GetLevel(Buyer(), Upgrade.Id.View()) };
	const int Cost{ Shop().GetNextCost(Buyer(), Upgrade.Id.View()) };
	const bool bIsOpen{ Shop().IsOpen(Buyer(), Upgrade.Id.View()) };
	const model::Color& Edge{ Cost < 0 ? Layout().NodeDone : (bIsOpen ? Layout().NodeReady : Layout().NodeLocked) };
	View.Frame->clear();
	DrawDisc(View.Frame, Edge);
	DrawRing(View.Frame, CurrentLevel, Upgrade.MaxLevel);
	if (!bIsOpen && CurrentLevel == 0)
	{
		DrawLock(View.Frame);
	}
	View.Root->setOpacity(bIsOpen || CurrentLevel > 0 ? 255 : LockedOpacity);

	View.Root->SetPartVisible("badge", Cost >= 0 && bIsOpen);
	View.Root->FindWidget("badge")->SetText("price", "{icon:bonus_coin} " + std::to_string(Cost));

	if (IsWeaponBranch(std::string(Upgrade.Branch.View())) && Upgrade.Step == 0)
	{
		return;
	}
	const cocos2d::Vec2 From{ ToCocos(Tree.GetLinkStart(InIndex)) };
	Links->drawSegment(From, View.Root->getPosition(), Layout().LinkWidth / 2, ToFill(CurrentLevel > 0 ? Layout().LinkOn : Layout().LinkOff));
}

void UpgradesScene::RefreshTab(const int InTab)
{
	const std::string& Branch{ WeaponTabs[InTab].Branch };
	NodeView& View{ Tabs[InTab] };
	const bool bSelected{ Branch == SelectedWeapon };
	const bool bUnlocked{ IsWeaponUnlocked(Branch) };
	View.Frame->clear();
	DrawDisc(View.Frame, bSelected ? Layout().NodeDone : (bUnlocked ? Layout().NodeReady : Layout().NodeLocked));
	View.Root->setOpacity(bUnlocked || bSelected ? 255 : LockedOpacity);
}

void UpgradesScene::DrawTabLinks()
{
	TabLinks->clear();
	for (int Tab = 0; Tab < static_cast<int>(Tabs.Size()); ++Tab)
	{
		const cocos2d::Node* const Root = Tabs[Tab].Root;
		const bool bSelected{ WeaponTabs[Tab].Branch == SelectedWeapon };
		if (Root->getScale() > 0.0f && (bWeaponsOpen || WeaponsMoveLeft > 0.0f))
		{
			TabLinks->drawSegment(Root->getPosition(), ToCocos(Layout().TurretPoint), Layout().LinkWidth / 2, ToFill(bSelected ? Layout().LinkOn : Layout().LinkOff));
		}
	}
}

void UpgradesScene::update(const float InDelta)
{
	Scene::update(InDelta);
	WeaponsMoveLeft = std::max(WeaponsMoveLeft - InDelta, 0.0f);
	DrawTabLinks();
	if (WeaponsMoveLeft <= 0.0f)
	{
		unscheduleUpdate();
	}
}

std::string UpgradesScene::DescribeEffect(const UpgradeDef& InUpgrade) const
{
	const int Level{ Shop().GetLevel(Buyer(), InUpgrade.Id.View()) };
	const auto Format = [&InUpgrade](const int InLevels)
	{
		if (!InUpgrade.Modifiers.IsEmpty())
		{
			const StatModifier& Modifier = InUpgrade.Modifiers[0];
			if (Modifier.Add != 0.0f)
			{
				return cocos2d::StringUtils::format("+%g", Modifier.Add * static_cast<float>(InLevels));
			}
			return cocos2d::StringUtils::format("+%d%%", static_cast<int>(std::lround((std::pow(Modifier.Mul, InLevels) - 1.0f) * 100.0f)));
		}
		if (InUpgrade.WeaponDamage != 0)
		{
			return cocos2d::StringUtils::format("+%d", InUpgrade.WeaponDamage * InLevels);
		}
		if (InUpgrade.WeaponReload != 1.0f)
		{
			return cocos2d::StringUtils::format("-%d%%", static_cast<int>(std::lround((1.0f - std::pow(InUpgrade.WeaponReload, InLevels)) * 100.0f)));
		}
		return std::string();
	};
	const std::string AtMax{ Format(InUpgrade.MaxLevel) };
	if (AtMax.empty())
	{
		return std::string();
	}
	return "\n" + Text("UPGRADE_NOW") + ": " + (Level > 0 ? Format(Level) : std::string("0")) + "\n" + Text("UPGRADE_AT_MAX") + ": " + AtMax;
}

void UpgradesScene::RefreshPanel()
{
	if (IsTab(Focused))
	{
		const viewmodel::UpgradeWeaponTab& Tab{ WeaponTabs[Focused - Tree.GetNodeCount()] };
		Texts->SetIconFrame("icon", Tab.Icon);
		Texts->SetPartFraction("progress", 0.0f);
		Texts->SetText("name", Text(Tab.NameKey));
		Texts->SetText("info", std::string());
		Texts->SetText("level", std::string());
		Texts->SetText("need", std::string());
		Buy->SetText(Text("UPGRADE_BUY"));
		Buy->SetEnabled(false);
		return;
	}
	const UpgradeDef& Upgrade{ *Upgrades[Focused] };
	const int Cost{ Shop().GetNextCost(Buyer(), Upgrade.Id.View()) };
	const bool bIsOpen{ Shop().IsOpen(Buyer(), Upgrade.Id.View()) };
	Texts->SetIconFrame("icon", std::string(Upgrade.Icon.View()));
	Texts->SetPartFraction("progress", static_cast<float>(Shop().GetLevel(Buyer(), Upgrade.Id.View())) / static_cast<float>(std::max(1, Upgrade.MaxLevel)));
	Texts->SetText("name", Text(std::string(Upgrade.NameKey.View())));
	Texts->SetText("info", Text(std::string(Upgrade.NameKey.View()) + "_INFO") + DescribeEffect(Upgrade));
	Texts->SetText("level", Text("UPGRADE_LEVEL") + " " + std::to_string(Shop().GetLevel(Buyer(), Upgrade.Id.View())) + " / " + std::to_string(Upgrade.MaxLevel));
	Texts->SetText("need", bIsOpen ? std::string() : GetRequirementText(Upgrade));
	Buy->SetText(Cost < 0 ? Text("UPGRADE_MAX") : (bIsOpen ? Text("UPGRADE_BUY") + "  {icon:bonus_coin} " + std::to_string(Cost) : Text("UPGRADE_LOCKED")));
	Buy->SetEnabled(Shop().CanBuy(Buyer(), Upgrade.Id.View()));
}

void UpgradesScene::SetFocus(const int InIndex)
{
	if (InIndex < 0 || InIndex >= GetFocusCount())
	{
		return;
	}
	Focused = InIndex;
	if (bWeaponsOpen && !IsTab(Focused))
	{
		SetWeaponsOpen(false);
	}
	if (IsTab(Focused) && WeaponTabs[Focused - Tree.GetNodeCount()].Branch != SelectedWeapon)
	{
		SelectedWeapon = WeaponTabs[Focused - Tree.GetNodeCount()].Branch;
		Refresh();
		return;
	}
	FocusRing->clear();
	FocusRing->setLineWidth(Layout().FocusWidth);
	FocusRing->drawCircle(GetFocusPosition(Focused), Layout().NodeSize / 2 + Layout().FocusGap, 0.0f, CircleSegments, false, ToFill(Layout().FocusColor));
	RefreshPanel();
}

void UpgradesScene::Move(const model::Vec2f& InDirection)
{
	TArray<model::Vec2f> Positions;
	TArray<uint8_t> Selectable;
	for (int Index = 0; Index < GetFocusCount(); ++Index)
	{
		const cocos2d::Vec2 Position{ GetFocusPosition(Index) };
		Positions.EmplaceBack(Position.x, Position.y);
		Selectable.PushBack(IsShown(Index) ? 1 : 0);
	}
	SetFocus(model::NodeNavigator::FindNext(Positions, Selectable, Focused, InDirection));
}

void UpgradesScene::Confirm()
{
	if (IsTab(Focused) && !bWeaponsOpen)
	{
		SetWeaponsOpen(true);
		return;
	}
	if (IsTab(Focused))
	{
		SetWeaponsOpen(false);
		for (int Index = 0; Index < Tree.GetNodeCount(); ++Index)
		{
			if (IsShown(Index) && IsWeaponBranch(std::string(Upgrades[Index]->Branch.View())) && Upgrades[Index]->Step == 0)
			{
				SetFocus(Index);
			}
		}
		return;
	}
	// the layout editor buys nothing
	if (bEditingLayout || Focused < 0 || Focused >= Tree.GetNodeCount() || !Shop().Buy(Buyer(), Upgrades[Focused]->Id.View()))
	{
		return;
	}
	GameContext::Get<AudioManager>().Play(ids::sounds::BonusPickup);
	Refresh();
}

PlayerProfile& UpgradesScene::Buyer() const
{
	return GameContext::Get<ProfileManager>().GetProfileAt(BuyerIndex);
}

void UpgradesScene::CycleProfile(const int InStep)
{
	const std::size_t Count{ GameContext::Get<ProfileManager>().GetProfileCount() };
	if (bEditingLayout || !ProfilePick)
	{
		return;
	}
	BuyerIndex = (BuyerIndex + static_cast<std::size_t>(static_cast<int>(Count) + InStep)) % Count;
	Refresh();
}

void UpgradesScene::onExit()
{
	if (ProfilePick)
	{
		widgets::SetTabsHint(false);
	}
	Scene::onExit();
}

bool UpgradesScene::IsShown(const int InIndex) const
{
	if (IsTab(InIndex))
	{
		return bWeaponsOpen || WeaponTabs[InIndex - Tree.GetNodeCount()].Branch == SelectedWeapon;
	}
	const std::string Branch(Upgrades[InIndex]->Branch.View());
	return (bEditingLayout || !Shop().IsHidden(Upgrades[InIndex]->Id.View())) && (!IsWeaponBranch(Branch) || Branch == SelectedWeapon);
}

bool UpgradesScene::IsTab(const int InIndex) const
{
	return InIndex >= Tree.GetNodeCount() && InIndex < GetFocusCount();
}

bool UpgradesScene::IsWeaponBranch(const std::string& InBranch) const
{
	const auto& Weapons{ WeaponTabs };
	return std::any_of(Weapons.begin(), Weapons.end(), [&InBranch](const viewmodel::UpgradeWeaponTab& InTab)
		{ return InTab.Branch == InBranch; });
}

bool UpgradesScene::IsWeaponUnlocked(const std::string& InBranch) const
{
	for (const UpgradeDef& Upgrade : Shop().GetUpgrades())
	{
		if (Upgrade.Branch == InBranch && !Upgrade.UnlockWeapon.IsEmpty() && Shop().GetLevel(Buyer(), Upgrade.Id.View()) == 0)
		{
			return false;
		}
	}
	return true;
}

int UpgradesScene::GetFocusCount() const
{
	return Tree.GetNodeCount() + static_cast<int>(Tabs.Size());
}

cocos2d::Vec2 UpgradesScene::GetFocusPosition(const int InIndex) const
{
	return IsTab(InIndex) ? GetTabTarget(InIndex - Tree.GetNodeCount()) : Views[InIndex].Root->getPosition();
}

int UpgradesScene::FindNodeAt(const cocos2d::Vec2& InPoint) const
{
	const float Radius{ Layout().NodeSize / 2 };
	for (int Index = 0; Index < GetFocusCount(); ++Index)
	{
		if (IsShown(Index) && InPoint.distance(GetFocusPosition(Index)) <= Radius)
		{
			return Index;
		}
	}
	return -1;
}

cocos2d::Scene* UpgradesScene::CreateLayoutEditor()
{
	UpgradesScene* const Editor = UpgradesScene::create();
	if (Editor)
	{
		Editor->OpenLayoutEditor();
	}
	return Editor;
}

void UpgradesScene::OpenLayoutEditor()
{
	bEditingLayout = true;
	// A debug tool: its texts are not translated.
	Buy->setVisible(false);
	// no profile picking here, so no button and no hint for its keys
	if (ProfilePick)
	{
		ProfilePick->setVisible(false);
		ProfilePick = nullptr;
		widgets::SetTabsHint(false);
	}
	const cocos2d::Size ButtonSize{ widgets::ScaleUi(cocos2d::Size(Layout().ButtonWidth, Layout().ButtonHeight)) };
	PanelButtons->AppendNode(widgets::Button::create("Change icon", ButtonSize, [this]()
		{ OpenIconPicker(); }));
	PanelButtons->AppendNode(widgets::Button::create("Save layout", ButtonSize, [this]()
		{ SaveLayout(); }));
	Handles = cocos2d::DrawNode::create();
	addChild(Handles, 5);
	EditMessage = cocos2d::Label::createWithSystemFont("Click works as in the shop. Drag moves a node, a square or an open weapon.", "Arial", 18);
	// above the control hints bar
	EditMessage->setPosition(DesignWidth / 3, 76.0f);
	addChild(EditMessage, 5);
	ApplyBranches();
}

void UpgradesScene::Leave()
{
	if (!bEditingLayout)
	{
		SwitchScene(MenuScene::CreateScene());
		return;
	}
	if (HasUnsavedEdits() && !bDiscardAsked)
	{
		bDiscardAsked = true;
		EditMessage->setString("Not saved. Press Back again to discard the changes.");
		return;
	}
	SwitchScene(WidgetEditorScene::CreateScene());
}

UpgradesScene::Handle UpgradesScene::FindHandle(const cocos2d::Vec2& InPoint) const
{
	const float Radius{ Layout().NodeSize / 2 };
	const auto FindBranch = [this](const std::string_view InId)
	{
		for (int Index = 0; Index < static_cast<int>(Branches.Size()); ++Index)
		{
			if (Branches[Index].Id == InId)
			{
				return Index;
			}
		}
		return -1;
	};
	for (int Index = 0; Index < Tree.GetNodeCount(); ++Index)
	{
		if (IsShown(Index) && InPoint.distance(Views[Index].Root->getPosition()) <= Radius)
		{
			return { FindBranch(Upgrades[Index]->Branch.View()), Upgrades[Index]->Step };
		}
	}
	for (int Index = 0; Index < static_cast<int>(Branches.Size()); ++Index)
	{
		const bool bHiddenTab{ !bWeaponsOpen && IsWeaponBranch(std::string(Branches[Index].Id.View())) };
		if (!Branches[Index].bFromParent && !bHiddenTab && InPoint.distance(ToCocos(Branches[Index].Origin)) <= Radius)
		{
			return { Index, -1 };
		}
	}
	return {};
}

void UpgradesScene::DragHandle(const cocos2d::Vec2& InPoint)
{
	if (Dragged.Branch < 0)
	{
		return;
	}
	bDiscardAsked = false;
	model::UpgradeBranch& Branch{ Branches[Dragged.Branch] };
	const model::Vec2f Point(std::round(InPoint.x), std::round(InPoint.y));
	if (Dragged.Step < 0)
	{
		Branch.Origin = Point;
	}
	else if (Dragged.Step == 0)
	{
		Branch.Anchor = Point;
	}
	else
	{
		const float Steps{ static_cast<float>(Dragged.Step) };
		Branch.Step = model::Vec2f(std::round((Point.X - Branch.Anchor.X) / Steps), std::round((Point.Y - Branch.Anchor.Y) / Steps));
	}
	ApplyBranches();
}

void UpgradesScene::ApplyBranches()
{
	// the same upgrades in the same order, so the node views still match by index
	Tree.SetBranches(Branches);
	Tree.Build(Placed);
	for (int Index = 0; Index < Tree.GetNodeCount(); ++Index)
	{
		Views[Index].Root->setPosition(ToCocos(Tree.GetPosition(Index)));
	}
	for (int Tab = 0; Tab < static_cast<int>(Tabs.Size()); ++Tab)
	{
		for (const model::UpgradeBranch& Branch : Branches)
		{
			if (Branch.Id == WeaponTabs[Tab].Branch)
			{
				TabHomes[Tab] = ToCocos(Branch.Origin);
			}
		}
		cocos2d::Node* const Root = Tabs[Tab].Root;
		Root->stopAllActions();
		Root->setPosition(GetTabTarget(Tab));
		Root->setScale(bWeaponsOpen || WeaponTabs[Tab].Branch == SelectedWeapon ? 1.0f : 0.0f);
	}
	Refresh();
}

void UpgradesScene::DrawHandles()
{
	if (!Handles)
	{
		return;
	}
	Handles->clear();
	if (!bEditingLayout)
	{
		return;
	}
	const cocos2d::Vec2 Half(7.0f, 7.0f);
	for (const model::UpgradeBranch& Branch : Branches)
	{
		if (!Branch.bFromParent && !IsWeaponBranch(std::string(Branch.Id.View())))
		{
			Handles->drawSolidRect(ToCocos(Branch.Origin) - Half, ToCocos(Branch.Origin) + Half, ToFill(Layout().FocusColor));
		}
	}
}

bool UpgradesScene::HasUnsavedEdits() const
{
	bool bEdited{ !NewIcons.IsEmpty() };
	for (std::size_t Index = 0; Index < Branches.Size(); ++Index)
	{
		const model::UpgradeBranch& Now{ Branches[Index] };
		const model::UpgradeBranch& Before{ SavedBranches[Index] };
		bEdited = bEdited || !(Now.Origin == Before.Origin) || !(Now.Anchor == Before.Anchor) || !(Now.Step == Before.Step);
	}
	return bEdited;
}

void UpgradesScene::OpenIconPicker()
{
	if (IconPicker)
	{
		return;
	}
	if (Focused < 0 || Focused >= Tree.GetNodeCount())
	{
		EditMessage->setString("Click an upgrade first (a weapon's own icon comes from the weapon).");
		return;
	}
	const model::IConfigNode* const Icons = config_refs::GetConfig(ids::configs::EditorDev).FindChild("upgrade_icons");
	const int Count{ Icons ? static_cast<int>(Icons->GetItemCount()) : 0 };
	const int Rows{ (Count + IconColumns - 1) / IconColumns };
	const cocos2d::Vec2 TopLeft(Layout().PanelX / 2 - IconColumns * IconCell / 2, DesignHeight / 2 + Rows * IconCell / 2);
	IconPicker = cocos2d::Node::create();
	addChild(IconPicker, 20);
	auto* const Back = cocos2d::DrawNode::create();
	Back->drawSolidRect(TopLeft - cocos2d::Vec2(8.0f, Rows * IconCell + 8.0f), TopLeft + cocos2d::Vec2(IconColumns * IconCell + 8.0f, 8.0f), ToFill(Layout().NodeFill));
	IconPicker->addChild(Back);
	PickerIcons.Clear();
	for (int Index = 0; Index < Count; ++Index)
	{
		const std::string Name{ Icons->GetItem(static_cast<std::size_t>(Index))->ReadString().value_or(std::string()) };
		cocos2d::SpriteFrame* const Frame = view::cocos::FindFrame(Name);
		if (!Frame)
		{
			continue;
		}
		const cocos2d::Vec2 Center{ TopLeft + cocos2d::Vec2((Index % IconColumns + 0.5f) * IconCell, -(Index / IconColumns + 0.5f) * IconCell) };
		auto* const Sprite = cocos2d::Sprite::createWithSpriteFrame(Frame);
		Sprite->setScale(IconSize / std::max(1.0f, std::max(Sprite->getContentSize().width, Sprite->getContentSize().height)));
		Sprite->setPosition(Center);
		IconPicker->addChild(Sprite);
		PickerIcons.PushBack({ Name, Center });
	}
}

void UpgradesScene::PickIcon(const cocos2d::Vec2& InPoint)
{
	for (const auto& [Name, Center] : PickerIcons)
	{
		if (std::abs(InPoint.x - Center.x) <= IconCell / 2 && std::abs(InPoint.y - Center.y) <= IconCell / 2)
		{
			Views[Focused].Root->SetIconFrame("icon", Name);
			Texts->SetIconFrame("icon", Name);
			Shop().SetIcon(Upgrades[Focused]->Id.View(), Name);
			NewIcons.PushBack({ Focused, Name });
			bDiscardAsked = false;
			break;
		}
	}
	IconPicker->removeFromParent();
	IconPicker = nullptr;
}

void UpgradesScene::SaveLayout()
{
	const std::string Root{ GameContext::Get<UiStyle>().GetEditor().DevResourcesRoot };
	if (Root.empty() || !std::filesystem::is_directory(Root))
	{
		EditMessage->setString("No source folder (dev_resources_root): not saved");
		return;
	}
	// rewrites one source config; false when a value to change is not found or the file cannot be written
	const auto Rewrite = [&Root](const model::ResourceId& InConfig, const auto& InPatch)
	{
		const std::string Path = model::JoinSourcePath(Root, config_refs::ResolveId(InConfig).View());
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Content;
		Content << In.rdbuf();
		std::string Written{ Content.str() };
		In.close();
		if (!InPatch(Written))
		{
			return false;
		}
		return dev_files::Write(Root, config_refs::ResolveId(InConfig).View(), Written);
	};
	const bool bBranches = Rewrite(ids::configs::UiScreenLayout, [this](std::string& InOutText)
		{
		for (std::size_t Index = 0; Index < Branches.Size(); ++Index)
		{
			const model::UpgradeBranch& Now{ Branches[Index] };
			const model::UpgradeBranch& Before{ SavedBranches[Index] };
			const std::pair<const char*, std::pair<model::Vec2f, model::Vec2f>> Points[] = {
				{ "origin", { Now.Origin, Before.Origin } }, { "anchor", { Now.Anchor, Before.Anchor } }, { "step", { Now.Step, Before.Step } } };
			for (const auto& [Key, Values] : Points)
			{
				if (!(Values.first == Values.second) && !model::UpgradeTree::PatchBranchPoint(InOutText, Now.Id.View(), Key, Values.first))
				{
					return false;
				}
			}
		}
		return true; });
	const bool bIcons = NewIcons.IsEmpty() || Rewrite(ids::configs::UpgradeTree, [this](std::string& InOutText)
							{
		for (const auto& [Index, Name] : NewIcons)
		{
			if (!model::UpgradeTree::PatchNodeIcon(InOutText, Upgrades[Index]->Id.View(), Name))
			{
				return false;
			}
		}
		return true; });
	if (!bBranches || !bIcons)
	{
		EditMessage->setString("Not saved: could not rewrite the config");
		return;
	}
	SavedBranches = Branches;
	NewIcons.Clear();
	GameContext::Get<UiStyle>().SetUpgradeBranches(Branches);
	EditMessage->setString("Saved");
}

std::string UpgradesScene::GetRequirementText(const UpgradeDef& InUpgrade) const
{
	const UpgradeDef* const Requirement = Shop().GetRequirement(InUpgrade.Id.View());
	if (!Requirement)
	{
		return std::string();
	}
	const std::string RequiredLevel{ InUpgrade.RequiresLevel > 1 ? " " + Text("UPGRADE_LEVEL") + " " + std::to_string(InUpgrade.RequiresLevel) : std::string() };
	return Text("UPGRADE_NEEDS") + ": " + Text(std::string(Requirement->NameKey.View())) + RequiredLevel;
}

} // namespace game::view::cocos
