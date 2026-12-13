#include "scenes/WidgetEditorScene.h"
#include "scenes/MenuScene.h"

#include <algorithm>
#include <optional>
#include <string>

#include "core/BuildInfo.h"
#include "core/GameConstants.h"
#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/level/LevelLoader.h"
#include "model/editor/CustomLibrary.h"
#include "scenes/EditorScene.h"
#include "scenes/GameScene.h"
#include "scenes/LoadingScene.h"
#include "scenes/SceneUtils.h"
#include "scenes/SettingsScene.h"
#include "scenes/UpgradesScene.h"
#include "services/ConfigRefs.h"
#include "services/DifficultyManager.h"
#include "services/InputManager.h"
#include "services/MusicManager.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "services/TankCondition.h"
#include "services/ResourceManager.h"
#include "game/ObjectsFactory.h"
#include "game/TankStateScript.h"
#include "game/objects/Vehicle.h"
#include "services/UiStyle.h"
#include "templates/TFunction.h"
#include "tests/Galleries.h"
#include "model/render/WidgetLayout.h"
#include "ui/LayoutWidget.h"
#include "ui/MenuBuilder.h"
#include "ui/WidgetFactory.h"
#include "ui/Widgets.h"
#include "templates/TContainers.h"
#include "view/cocos/CocosObjectVisual.h"

namespace game::view::cocos
{

namespace
{
	int BestScoreFor(const PlayerProfile& InProfile)
	{
		auto* const Found = InProfile.BestScores.Find(GameContext::Get<DifficultyManager>().GetCurrent().Id);
		return Found ? *Found : 0;
	}

	constexpr int OverlayZ{ 100 };
	constexpr float GarageTankTiles{ 1.1f };
	constexpr float GarageTankSize{ 130.0f };
	constexpr float SeatTankSize{ 130.0f };
	constexpr float SeatTankFreeOpacity{ 0.55f };
	constexpr int GarageTankColorSlot{ 0 };
	constexpr int SeatTankColorSlot{ 1 };

	std::string Text(const char* const InId)
	{
		return GameContext::Get<StringsManager>().GetString(InId);
	}

	int NextLevelIndex()
	{
		const int Count{ LevelLoader::GetBuiltinCount() };
		return std::max(0, std::min(GameContext::Get<ProfileManager>().GetOwner().LevelsCompleted, Count - 1));
	}

	LayoutWidget* FindContainer(LayoutWidget& InRoot, const std::string& InId)
	{
		if (LayoutWidget* const Direct = InRoot.FindWidget(InId))
		{
			return Direct;
		}
		for (const char* const Host : { "panel", "side" })
		{
			LayoutWidget* const Inner = InRoot.FindWidget(Host);
			if (!Inner)
			{
				continue;
			}
			if (LayoutWidget* const Found = Inner->FindWidget(InId))
			{
				return Found;
			}
			LayoutWidget* const Garage = Inner->FindWidget("garage");
			if (Garage && InId == "body")
			{
				return Garage->FindWidget("body");
			}
			LayoutWidget* const Body = Garage ? Garage->FindWidget("body") : nullptr;
			if (Body && Body->FindWidget(InId))
			{
				return Body->FindWidget(InId);
			}
		}
		return nullptr;
	}

	LayoutWidget* FindSeat(LayoutWidget& InRoot)
	{
		LayoutWidget* const Side = InRoot.FindWidget("side");
		return Side ? Side->FindWidget("seat") : nullptr;
	}

	std::string PadText(const char* const InId, const model::DeviceId InDevice)
	{
		std::string Result{ Text(InId) };
		const std::size_t At{ Result.find("{0}") };
		if (At != std::string::npos)
		{
			Result.replace(At, 3, std::to_string(static_cast<int>(InDevice - model::FirstPadDevice) + 1));
		}
		return Result;
	}

	cocos2d::Vec2 CenterInScene(cocos2d::Node& InScene, cocos2d::Node& InNode)
	{
		const cocos2d::Size Size{ InNode.getContentSize() };
		const cocos2d::Vec2 Anchor{ InNode.getAnchorPoint() };
		const cocos2d::Vec2 Center((0.5f - Anchor.x) * Size.width, (0.5f - Anchor.y) * Size.height);
		const cocos2d::Vec2 Local{ InNode.getPosition() + cocos2d::Vec2(Center.x * InNode.getScaleX(), Center.y * InNode.getScaleY()) };
		return InScene.convertToNodeSpace(InNode.getParent()->convertToWorldSpace(Local));
	}

	void CenterPreview(cocos2d::Node& InScene, cocos2d::Node& InSlot, cocos2d::Node& InStage, CocosObjectVisual* const InVisual)
	{
		const cocos2d::Vec2 SlotCenter{ CenterInScene(InScene, InSlot) };
		if (!InVisual || !InVisual->GetNode())
		{
			InStage.setPosition(SlotCenter);
			return;
		}
		cocos2d::Node* const Tank = InVisual->GetNode();
		const model::Vec2f VisualSize{ InVisual->GetSize() };
		const cocos2d::Vec2 Anchor{ Tank->getAnchorPoint() };
		const cocos2d::Vec2 AnchorOffset((0.5f - Anchor.x) * VisualSize.X, (0.5f - Anchor.y) * VisualSize.Y);
		const cocos2d::Vec2 TankCenter{ Tank->getPosition() + cocos2d::Vec2(AnchorOffset.x * Tank->getScaleX(), AnchorOffset.y * Tank->getScaleY()) };
		InStage.setPosition(SlotCenter - cocos2d::Vec2(TankCenter.x * InStage.getScaleX(), TankCenter.y * InStage.getScaleY()));
	}
}

cocos2d::Scene* MenuScene::CreateScene()
{
	return MenuScene::create();
}

bool MenuScene::init()
{
	if (!Scene::init())
	{
		return false;
	}

	GameContext::Get<MusicManager>().Request(model::MusicMood::Menu);
	addChild(widgets::CreateControlHints(), 50);

	Group = WidgetFactory::Create(ids::widgets::MainMenu);
	const viewmodel::MenuDef* const Menu = GameContext::Get<UiStyle>().FindMenu(ids::menus::MainMenu);
	if (!Group || !Menu)
	{
		return false;
	}
	addChild(Group);
	for (const viewmodel::MenuTextDef& Current : Menu->Texts)
	{
		if (!Current.Key.empty())
		{
			Group->FindWidget("panel")->SetText(Current.Child, MenuText(Current));
		}
	}
	ShowStatus();

	const TankCondition Condition{ TankCondition::ForProfile(GameContext::Get<ProfileManager>().GetOwner().Id.View()) };
	model::CustomLibrary Customs;
	Customs.Load(GameContext::Get().GetStorage());
	TArray<widgets::Overlay::ButtonSpec> CampaignButtons;
	for (const model::CampaignDef& Campaign : Customs.GetCampaigns())
	{
		if (Campaign.LevelIds.IsEmpty())
		{
			continue;
		}
		const std::string Id{ Campaign.Id.ToString() };
		const int Next{ Customs.GetNextPosition(Id) };
		CampaignButtons.PushBack({ Campaign.Name.ToString() + "  " + std::to_string(Campaign.CompletedLevels) + "/" + std::to_string(Campaign.LevelIds.Size()),
			[Id, Next]()
			{ SwitchScene(GameScene::CreateCampaignScene(FPersistentString::Find(Id), Next)); } });
	}
	CampaignButtons.PushBack({ Text("MENU_BACK"), []()
		{ SwitchScene(MenuScene::CreateScene()); } });

	MenuBindings Bindings;
	Bindings.Conditions = {
		{ "has_progress", []()
			{ return GameContext::Get<ProfileManager>().HasProgress(); } },
		{ "damaged", [Condition]()
			{ return Condition.IsDamaged(); } },
		{ "can_repair", [Condition]()
			{ return Condition.CanAffordRepair(); } }
	};
	Bindings.Values = {
		{ "next_level", []()
			{ return Text("MENU_LEVEL") + " " + std::to_string(NextLevelIndex() + 1); } },
		{ "repair_cost", [Condition]()
			{ return std::to_string(Condition.GetRepairCost()); } }
	};
	Bindings.Actions = {
		{ "play", [this]()
			{ ContinueGame(); } },
		{ "new_game", [this]()
			{ AskNewGame(); } },
		{ "upgrades", []()
			{ SwitchScene(UpgradesScene::CreateScene()); } },
		{ "editor", []()
			{ SwitchScene(EditorScene::CreateScene()); } },
		{ "custom", [this, CampaignButtons]()
			{ ShowCustomMenu(CampaignButtons); } },
		{ "settings", []()
			{ SwitchScene(SettingsScene::CreateScene()); } },
		{ "debug", [this]()
			{ ShowDebugMenu(); } },
		{ "seat", [this]()
			{ ToggleSeat(); } },
		{ "seat_profile", [this]()
			{
				GameContext::Get<ProfileManager>().CycleSeatProfile(1);
				RefreshSeat();
			} },
		{ "seat_repair", [this]()
			{
				if (TankCondition::ForProfile(GameContext::Get<ProfileManager>().GetSeatProfileId(1)).Repair())
				{
					ShowStatus();
					RefreshSeat();
				}
			} },
		{ "credits", [this]()
			{ ShowCredits(); } },
		{ "repair", []()
			{
				if (TankCondition::ForProfile(GameContext::Get<ProfileManager>().GetOwner().Id.View()).Repair())
				{
					SwitchScene(MenuScene::CreateScene());
				}
			} },
		{ "quit", []()
			{ cocos2d::Director::getInstance()->end(); } }
	};

	auto List{ widgets::ButtonList::create() };
	addChild(List);
	MenuButtons = List;
	const cocos2d::Size DefaultSize{ widgets::ScaleUi(cocos2d::Size(widgets::GetMenuButtonMetrics(Menu, "main").Width, widgets::GetMenuButtonMetrics(Menu, "main").Height)) };
	for (const MenuEntry& Entry : ResolveMenuEntries(*Menu, Bindings, false))
	{
		LayoutWidget* Host{ FindContainer(*Group, Entry.Item->Container.empty() ? Menu->Container : Entry.Item->Container) };
		if (Entry.Item->Container == "seat")
		{
			LayoutWidget* const Seat = FindSeat(*Group);
			Host = Seat ? Seat->FindWidget("buttons") : nullptr;
		}
		if (!Host)
		{
			continue;
		}
		widgets::Button* const NewButton = widgets::CreateEntryButton(Entry, DefaultSize);
		if (Entry.Item->Id == "repair")
		{
			NewButton->SetText(Entry.Caption + "  {icon:bonus_coin} " + std::to_string(Condition.GetRepairCost()));
		}
		if (Entry.Item->Id == "seat")
		{
			SeatButton = NewButton;
		}
		if (Entry.Item->Id == "seat_profile")
		{
			SeatProfileButton = NewButton;
		}
		if (Entry.Item->Id == "seat_repair")
		{
			SeatRepairButton = NewButton;
		}
		Host->AppendNode(NewButton);
		List->AddButton(NewButton);
	}

	if (LayoutWidget* const Garage = FindContainer(*Group, "body"))
	{
		Garage->SetFlag("damaged", Condition.IsDamaged());
		Garage->SetPartFraction("durability", Condition.GetHealthShare());
		Group->Relayout();
		ShowGarageTank(*Garage, Condition);
		Garage->SetText("condition", Text("MENU_CONDITION") + ": " + std::to_string(static_cast<int>(std::lround(Condition.GetHealthShare() * 100))) + "%");
	}
	if (LayoutWidget* const Seat = FindSeat(*Group))
	{
		Group->Relayout();
		ShowSeatTank(*Seat);
		RefreshSeat();
	}
	scheduleOnce([this](const float)
		{ RefreshPreviewLayout(); }, 0.01f, "menu_preview_layout");
	// A Start pressed in another menu is stale here.
	model::DeviceId Stale{ 0 };
	GameContext::Get<InputManager>().TakeMenuOffer(Stale);
	scheduleUpdate();
	return true;
}

void MenuScene::onEnterTransitionDidFinish()
{
	TypedScene::onEnterTransitionDidFinish();
	bPreviewTransitionReady = true;
	RefreshPreviewLayout();
}

void MenuScene::ShowSeatTank(LayoutWidget& InSeat)
{
	cocos2d::Node* const Slot = InSeat.FindPart("tank");
	if (!Slot)
	{
		return;
	}
	Slot->setName("MENU_SEAT_SLOT");
	const float Scale{ SeatTankSize * widgets::GetUiScale() / (TileSize * GarageTankTiles) };
	SeatStage = cocos2d::Node::create();
	SeatStage->setName("MENU_SEAT_STAGE");
	SeatStage->setScale(Scale);
	addChild(SeatStage, 1);
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ 0.0f, 0.0f }));
	Overrides.InsertOrAssign("name", model::JsonValue(std::string("SEAT_TANK")));
	Overrides.InsertOrAssign("color_slot", model::JsonValue(SeatTankColorSlot));
	SeatTank = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(GameContext::Get<ResourceManager>().ResolvePath(ids::configs::PlayerTank, model::ResourceKind::Config).View(), SeatStage, Overrides);
	if (!SeatTank)
	{
		return;
	}
	SeatTank->SetFrozen(true);
	SeatTank->SetPosition(model::Vec2f{ 0.0f, 0.0f });
	SeatTank->GetAttachments().SetActive("shadow", false);
	SeatTank->GetAttachments().SetActive("tilt", false);
	SeatTank->GetAttachments().Pulse("light");
	CenterPreview(*this, *Slot, *SeatStage, static_cast<CocosObjectVisual*>(SeatTank->GetVisual()));
	const cocos2d::Vec2 Center{ SeatStage->getPosition() };
	// The empty hatch: nobody drives this tank yet.
	if (LayoutWidget* const Hatch = LayoutWidget::Create(ids::widgets::SeatHatch))
	{
		Hatch->setScale(widgets::GetUiScale());
		Hatch->setPosition(Center);
		addChild(Hatch, 2);
		Hatch->runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(cocos2d::ScaleTo::create(0.7f, widgets::GetUiScale() * 1.15f), cocos2d::ScaleTo::create(0.7f, widgets::GetUiScale()), nullptr)));
		SeatHatch = Hatch;
	}
}

void MenuScene::RefreshSeat()
{
	LayoutWidget* const Seat = Group ? FindSeat(*Group) : nullptr;
	if (!Seat)
	{
		return;
	}
	InputManager& Input{ GameContext::Get<InputManager>() };
	const model::DeviceId Device{ Input.GetDeviceOfSlot(1) };
	const bool bTaken{ Input.IsSlotTaken(1) };
	const bool bLost{ bTaken && Input.IsSlotSuspended(1) };
	const int State{ !bTaken ? 0 : (bLost ? 1 : 2) };
	// A seated guest has a profile: the one this seat had last, or a new one.
	ProfileManager& Profiles{ GameContext::Get<ProfileManager>() };
	if (bTaken)
	{
		Profiles.EnsureSeatProfile(1);
	}
	const PlayerProfile* const Guest = Profiles.Find(Profiles.GetSeatProfileId(1));
	std::optional<TankCondition> Condition;
	if (bTaken && Guest)
	{
		Condition = TankCondition::ForProfile(Guest->Id.View());
	}
	std::string Shown{ std::to_string(State) + "/" + std::to_string(static_cast<int>(Device)) };
	if (Guest)
	{
		Shown += "/" + Guest->Id.ToString() + "/" + std::to_string(Condition ? Condition->GetDeaths() : 0) + "/" + std::to_string(Guest->Coins);
	}
	if (Shown == SeatShown)
	{
		return;
	}
	SeatShown = std::move(Shown);
	const char* const Caption = !bTaken ? "COOP_SEAT_FREE" : (bLost ? "COOP_SEAT_LOST" : (Device >= model::FirstPadDevice ? "COOP_SEAT_PAD" : "COOP_SEAT_KEYBOARD"));
	Seat->SetText("caption", PadText(Caption, Device));
	if (SeatButton)
	{
		SeatButton->SetText(Text(bTaken ? "COOP_SEAT_LEAVE" : "COOP_SEAT_JOIN"));
	}
	const bool bDamaged{ Condition && Condition->IsDamaged() };
	if (SeatProfileButton)
	{
		SeatProfileButton->setVisible(bTaken);
		SeatProfileButton->SetEnabled(bTaken);
		if (Guest)
		{
			std::string Name{ Text("COOP_PROFILE") };
			if (const std::size_t At = Name.find("{0}"); At != std::string::npos)
			{
				Name.replace(At, 3, Guest->Name);
			}
			SeatProfileButton->SetText(Name + "  {icon:bonus_coin} " + std::to_string(Guest->Coins));
		}
	}
	if (SeatRepairButton)
	{
		SeatRepairButton->setVisible(bDamaged);
		SeatRepairButton->SetEnabled(bDamaged && Condition->CanAffordRepair());
		if (bDamaged)
		{
			SeatRepairButton->SetText(Text("MENU_REPAIR") + "  {icon:bonus_coin} " + std::to_string(Condition->GetRepairCost()));
			SeatRepairButton->SetSubtitle(Text("MENU_CONDITION") + ": " + std::to_string(static_cast<int>(std::lround(Condition->GetHealthShare() * 100))) + "%");
		}
	}
	if (SeatTank)
	{
		SeatTank->SetColors(Guest ? Guest->Colors : model::TankSlotColors());
		TankStateScript::Apply(*SeatTank, TankStateScript::ForHealthShare(Condition ? Condition->GetHealthShare() : 1.0f));
		if (SeatTank->GetVisual())
		{
			SeatTank->GetVisual()->RefreshTankLook();
		}
	}
	Group->Relayout();
	if (MenuButtons)
	{
		MenuButtons->LeaveDisabled();
	}
	if (bPreviewLayoutReady)
	{
		RefreshPreviewLayout();
	}
	if (SeatHatch)
	{
		SeatHatch->setVisible(State != 2);
	}
	if (SeatTank)
	{
		SeatTank->SetVisualOpacity(State == 2 ? 1.0f : SeatTankFreeOpacity);
	}
}

void MenuScene::RefreshPreviewLayout()
{
	if (!Group)
	{
		return;
	}
	if (LayoutWidget* const Garage = FindContainer(*Group, "body"))
	{
		if (cocos2d::Node* const Slot = Garage->FindPart("tank"); Slot && GarageStage)
		{
			CenterPreview(*this, *Slot, *GarageStage, GarageTank ? static_cast<CocosObjectVisual*>(GarageTank->GetVisual()) : nullptr);
		}
	}
	if (LayoutWidget* const Seat = FindSeat(*Group))
	{
		if (cocos2d::Node* const Slot = Seat->FindPart("tank"); Slot && SeatStage)
		{
			CenterPreview(*this, *Slot, *SeatStage, SeatTank ? static_cast<CocosObjectVisual*>(SeatTank->GetVisual()) : nullptr);
			if (SeatHatch)
			{
				SeatHatch->setPosition(SeatStage->getPosition());
			}
		}
	}
	if (GarageTank)
	{
		GarageTank->SetCulled(false);
		GarageTank->SetVisualVisible(true);
		GarageTank->GetAttachments().Pulse("light");
	}
	if (SeatTank)
	{
		SeatTank->SetCulled(false);
		SeatTank->SetVisualVisible(true);
		SeatTank->GetAttachments().Pulse("light");
	}
	bPreviewLayoutReady = true;
}

void MenuScene::ToggleSeat()
{
	InputManager& Input{ GameContext::Get<InputManager>() };
	if (Input.IsSlotTaken(1))
	{
		Input.SetSolo();
	}
	else
	{
		WaitForJoin();
	}
}

void MenuScene::AskJoin(const model::DeviceId InDevice)
{
	TArray<widgets::Overlay::ButtonSpec> Buttons;
	MenuBindings Bindings;
	Bindings.Actions = {
		{ "yes", [this, InDevice]()
			{
				GameContext::Get<InputManager>().ConfirmJoin(InDevice);
				ClosePopup();
			} },
		{ "no", [this]()
			{ ClosePopup(); } }
	};
	const viewmodel::MenuDef* const Menu = GameContext::Get<UiStyle>().FindMenu(ids::menus::ConfirmJoin);
	if (!Menu)
	{
		return;
	}
	const TArray<MenuEntry> Entries{ ResolveMenuEntries(*Menu, Bindings, false) };
	for (const MenuEntry& Entry : Entries)
	{
		Buttons.PushBack({ Entry.Caption, Entry.Action });
	}
	JoinPopup = widgets::Overlay::create(Text("COOP_CONNECT_TITLE"), PadText("COOP_CONNECT_TEXT", InDevice), Buttons, widgets::GetMenuButtonMetrics(Menu, Menu->ButtonStyle).Height, ids::widgets::Overlay, &Entries);
	if (JoinPopup)
	{
		addChild(JoinPopup, OverlayZ);
	}
}

void MenuScene::WaitForJoin()
{
	MenuBindings Bindings;
	Bindings.Actions = {
		{ "no", [this]()
			{
				GameContext::Get<InputManager>().SetSolo();
				ClosePopup();
			} }
	};
	JoinPopup = widgets::Overlay::CreateFromMenu(ids::menus::JoinWait, Bindings);
	if (!JoinPopup)
	{
		return;
	}
	addChild(JoinPopup, OverlayZ);
	bWaitingJoin = true;
	GameContext::Get<InputManager>().StartJoin();
}

void MenuScene::ClosePopup()
{
	// Closed on the next frame: the button that asked for it is inside the popup.
	bWaitingJoin = false;
	if (JoinPopup)
	{
		JoinPopup->runAction(cocos2d::RemoveSelf::create());
		JoinPopup = nullptr;
	}
}

void MenuScene::update(const float InDelta)
{
	Scene::update(InDelta);
	InputManager& Input{ GameContext::Get<InputManager>() };
	model::DeviceId Offered{ 0 };
	if (Input.TakeMenuOffer(Offered) && !widgets::Overlay::IsShown() && !Input.IsSlotTaken(1))
	{
		AskJoin(Offered);
	}
	// A device answered, or its Escape cancelled the wait.
	if (bWaitingJoin && !Input.IsJoining())
	{
		ClosePopup();
		if (Input.IsSlotTaken(1))
		{
			Input.ReleaseMainSeat();
		}
		else
		{
			Input.SetSolo();
		}
	}
	RefreshSeat();
}

void MenuScene::ShowCustomMenu(const TArray<widgets::Overlay::ButtonSpec>& InCampaignButtons)
{
	const bool bHasCampaigns{ InCampaignButtons.Size() > 1 };
	MenuBindings Bindings;
	Bindings.Conditions = {
		{ "has_custom_level", []()
			{ return LevelLoader::HasCustom(); } },
		{ "has_custom_campaigns", [bHasCampaigns]()
			{ return bHasCampaigns; } }
	};
	Bindings.Actions = {
		{ "custom_level", []()
			{ SwitchScene(GameScene::CreateCustomScene(GameScene::Origin::Menu)); } },
		{ "custom_campaigns", [this, InCampaignButtons]()
			{
				addChild(widgets::Overlay::create(Text("MENU_CUSTOM_CAMPAIGNS"), std::string(), InCampaignButtons), OverlayZ);
			} },
		{ "editor", []()
			{ SwitchScene(EditorScene::CreateScene()); } },
		{ "back", []()
			{ SwitchScene(MenuScene::CreateScene()); } }
	};
	addChild(widgets::Overlay::CreateFromMenu(ids::menus::Custom, Bindings), OverlayZ);
}

void MenuScene::ShowGarageTank(LayoutWidget& InGarage, const TankCondition& InCondition)
{
	cocos2d::Node* const Slot = InGarage.FindPart("tank");
	if (!Slot)
	{
		return;
	}
	Slot->setName("MENU_GARAGE_SLOT");
	GarageStage = cocos2d::Node::create();
	GarageStage->setName("MENU_GARAGE_STAGE");
	GarageStage->setScale(GarageTankSize * widgets::GetUiScale() / (TileSize * GarageTankTiles));
	addChild(GarageStage, 1);
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ 0.0f, 0.0f }));
	Overrides.InsertOrAssign("name", model::JsonValue(std::string("GARAGE_TANK")));
	Overrides.InsertOrAssign("color_slot", model::JsonValue(GarageTankColorSlot));
	GarageTank = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(GameContext::Get<ResourceManager>().ResolvePath(ids::configs::PlayerTank, model::ResourceKind::Config).View(), GarageStage, Overrides);
	if (!GarageTank)
	{
		return;
	}
	GarageTank->SetFrozen(true);
	GarageTank->SetColors(GameContext::Get<ProfileManager>().GetOwner().Colors);
	GarageTank->SetPosition(model::Vec2f{ 0.0f, 0.0f });
	GarageTank->GetAttachments().SetActive("shadow", false);
	GarageTank->GetAttachments().SetActive("tilt", false);
	GarageTank->GetAttachments().Pulse("light");
	TankStateScript::Apply(*GarageTank, TankStateScript::ForHealthShare(InCondition.GetHealthShare()));
	if (GarageTank->GetVisual())
	{
		GarageTank->GetVisual()->RefreshTankLook();
	}
	CenterPreview(*this, *Slot, *GarageStage, static_cast<CocosObjectVisual*>(GarageTank->GetVisual()));
}

void MenuScene::onExit()
{
	if (GarageTank)
	{
		GarageTank->Destroy();
		GarageTank = FVehicleHandle();
	}
	if (SeatTank)
	{
		SeatTank->Destroy();
		SeatTank = FVehicleHandle();
	}
	if (bWaitingJoin)
	{
		GameContext::Get<InputManager>().CancelJoin();
		bWaitingJoin = false;
	}
	Scene::onExit();
}

void MenuScene::ShowStatus()
{
	const auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
	LayoutWidget* const Wallet = FindContainer(*Group, "wallet");
	if (!Wallet)
	{
		return;
	}
	Wallet->SetText("coins", "{icon:bonus_coin} " + std::to_string(CurrentProfile.Coins));
	Wallet->SetText("score", Text("HUD_SCORE") + ": " + std::to_string(BestScoreFor(CurrentProfile)));
}

void MenuScene::ShowCredits()
{
	TArray<widgets::Overlay::ButtonSpec> Buttons;
	Buttons.PushBack({ Text("MENU_BACK"), []()
		{ SwitchScene(MenuScene::CreateScene()); } });
	std::string Body{ Text("MENU_CREDITS_TEXT") + "\n\n" + Text("CREDITS_MUSIC") };
	const model::IConfigNode& Root{ GameContext::Get<ConfigReader>().GetConfig(config_refs::ResolveId(ids::configs::Credits)) };
	const model::IConfigNode* const Tracks = Root.FindChild("credits");
	TArray<std::string> Authors;
	for (size_t Index = 0; Tracks && Index < Tracks->GetItemCount(); ++Index)
	{
		const model::IConfigNode& Track{ *Tracks->GetItem(Index) };
		const std::string Author{ Track.GetValueOr("author", std::string()) };
		if (Author.empty() || std::find(Authors.begin(), Authors.end(), Author) != Authors.end())
		{
			continue;
		}
		Authors.PushBack(Author);
		Body += "\n" + Author;
	}
	addChild(widgets::Overlay::create(Text("MENU_CREDITS"), Body, Buttons, 0.0f, ids::widgets::Credits), OverlayZ);
}

void MenuScene::AskNewGame()
{
	if (!GameContext::Get<ProfileManager>().HasProgress())
	{
		StartNewGame();
		return;
	}
	MenuBindings Bindings;
	Bindings.Actions = {
		{ "yes", [this]()
			{ StartNewGame(); } },
		{ "no", []()
			{ SwitchScene(MenuScene::CreateScene()); } }
	};
	addChild(widgets::Overlay::CreateFromMenu(ids::menus::ConfirmNewGame, Bindings), OverlayZ);
}

void MenuScene::ShowDebugMenu()
{
	MenuBindings Bindings;
	Bindings.Actions = {
		{ "profile", [this]()
			{ ShowProfileEditor(); } },
		{ "galleries", [this]()
			{ ShowGalleries(); } },
		{ "widget_editor", []()
			{ SwitchScene(WidgetEditorScene::CreateScene()); } },
		{ "effects_editor", []()
			{ SwitchScene(GameScene::CreateEffectsEditorScene()); } },
		{ "light_editor", []()
			{ SwitchScene(GameScene::CreateLightEditorScene(0)); } },
		{ "back", []()
			{ SwitchScene(MenuScene::CreateScene()); } }
	};
	addChild(widgets::Overlay::CreateFromMenu(ids::menus::Debug, Bindings), OverlayZ);
}

void MenuScene::ShowProfileEditor()
{
	if (ProfileOverlay)
	{
		ProfileOverlay->removeFromParent();
		ProfileOverlay = nullptr;
	}
	const auto Change = [this](const TFunction<void(PlayerProfile&)>& InChange)
	{
		ProfileManager& Profiles = GameContext::Get<ProfileManager>();
		InChange(Profiles.GetOwner());
		Profiles.Save();
		ShowStatus();
		ShowProfileEditor();
	};
	MenuBindings Bindings;
	Bindings.Values = {
		{ "coins", []()
			{ return std::to_string(GameContext::Get<ProfileManager>().GetOwner().Coins); } },
		{ "levels", []()
			{ return std::to_string(GameContext::Get<ProfileManager>().GetOwner().LevelsCompleted); } },
		{ "score", []()
			{ return std::to_string(BestScoreFor(GameContext::Get<ProfileManager>().GetOwner())); } }
	};
	Bindings.Numbers = {
		{ "coins", { []()
					   { return GameContext::Get<ProfileManager>().GetOwner().Coins; },
					   [Change](const int InValue)
					   {
						   Change([InValue](PlayerProfile& InProfile)
							   { InProfile.Coins = InValue; });
					   } } },
		{ "levels", { []()
						{ return GameContext::Get<ProfileManager>().GetOwner().LevelsCompleted; },
						[Change](const int InValue)
						{
							Change([InValue](PlayerProfile& InProfile)
								{ InProfile.LevelsCompleted = InValue; });
						} } },
		{ "score", { []()
					   { return BestScoreFor(GameContext::Get<ProfileManager>().GetOwner()); },
					   [Change](const int InValue)
					   { Change([InValue](PlayerProfile& InProfile)
							 { InProfile.BestScores[GameContext::Get<DifficultyManager>().GetCurrent().Id] = InValue; InProfile.BestScore = std::max(InProfile.BestScore, InValue); }); } } }
	};
	Bindings.Actions = {
		{ "back", [this]()
			{
				ProfileOverlay->removeFromParent();
				ProfileOverlay = nullptr;
			} }
	};
	ProfileOverlay = widgets::Overlay::CreateFromMenu(ids::menus::ProfileEditor, Bindings);
	addChild(ProfileOverlay, OverlayZ + 1);
}

void MenuScene::ShowGalleries()
{
	TArray<widgets::Overlay::ButtonSpec> Buttons;
	for (const tests::GalleryEntry& Entry : tests::Galleries::GetAll())
	{
		const FPersistentString Id{ FPersistentString::Find(Entry.Id) };
		Buttons.PushBack({ Text(Entry.NameKey.c_str()), [Id]()
			{ tests::Galleries::Play(Id.View()); } });
	}
	Buttons.PushBack({ Text("BACK_DEBUG"), []()
		{ SwitchScene(MenuScene::CreateScene()); } });
	addChild(widgets::Overlay::create(Text("GALLERIES_TITLE"), Text("GALLERIES_TEXT"), Buttons), OverlayZ);
}

void MenuScene::StartNewGame()
{
	GameContext::Get<ProfileManager>().ResetProgress();
	GameContext::Get<ProfileManager>().Save();
	SwitchScene(LoadingScene::CreateForLevel(0));
}

void MenuScene::ContinueGame()
{
	SwitchScene(LoadingScene::CreateForLevel(NextLevelIndex()));
}

} // namespace game::view::cocos
