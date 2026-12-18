#include "ui/Hud.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/control/GameCommand.h"
#include "game/objects/Vehicle.h"
#include "game/ObjectsFactory.h"
#include "services/ConfigRefs.h"
#include "services/InputManager.h"
#include "services/StringsManager.h"
#include "services/UiStyle.h"
#include "ui/CocosConvert.h"
#include "ui/ScreenFit.h"
#include "ui/WidgetFactory.h"
#include "ui/Widgets.h"
#include "model/progression/DifficultyBook.h"
#include "core/GameSession.h"
#include "model/render/ScreenLayout.h"
#include "model/render/TankColors.h"
#include "view/cocos/fx/SpriteLight.h"

namespace game::view::cocos
{

namespace
{
	const viewmodel::HudLayout& Layout()
	{
		return GameContext::Get<UiStyle>().GetHud();
	}

	cocos2d::Color4F Paint(const model::Color& InColor)
	{
		return cocos2d::Color4F(ToCocos(InColor));
	}

	// Top bar

	// Player panel


	std::string Text(const std::string& InId)
	{
		return GameContext::Get<StringsManager>().GetString(InId);
	}

	/** The slot player 2's panel shows. */
	constexpr std::size_t SecondSlot{ 1 };
	/** Panels are laid out in a box of this width; player 2's box is mirrored inside it. */
	constexpr float PanelBoxWidth{ 512.0f };

	const model::TankColorSettings& SlotColors()
	{
		static const model::TankColorSettings Colors = []()
		{
			const model::IConfigNode* const Slots = config_refs::GetConfig(ids::configs::TankLook).FindChild("slots");
			return Slots ? model::TankColorSettings::FromNode(*Slots) : model::TankColorSettings{};
		}();
		return Colors;
	}

	const model::TankSlotColors& SlotColors(const std::size_t InSlot)
	{
		return SlotColors().GetSlot(static_cast<int>(InSlot));
	}

	cocos2d::Color3B SlotAccent(const std::size_t InSlot)
	{
		const model::TankSlotColors& Colors{ SlotColors(InSlot) };
		return Colors.bTurret ? ToCocos3B(Colors.Turret) : widgets::colors::Accent();
	}

	void DrawSlotFrame(cocos2d::DrawNode* const InNode, const float InSize, const cocos2d::Color4F& InBorder)
	{
		const cocos2d::Vec2 Low(-InSize / 2, -InSize / 2);
		const cocos2d::Vec2 High(InSize / 2, InSize / 2);
		InNode->clear();
		InNode->drawSolidRect(Low, High, InBorder);
		InNode->drawSolidRect(Low + cocos2d::Vec2(Layout().FrameBorder, Layout().FrameBorder), High - cocos2d::Vec2(Layout().FrameBorder, Layout().FrameBorder), Paint(Layout().Colors.SlotFill));
	}
}

Hud* Hud::create(const model::GameSession* const InSession)
{
	Hud* NewHud{ new (std::nothrow) Hud() };
	if (NewHud && NewHud->init(InSession))
	{
		NewHud->autorelease();
		return NewHud;
	}
	CC_SAFE_DELETE(NewHud);
	return nullptr;
}

bool Hud::init(const model::GameSession* const InSession)
{
	if (!Node::init())
	{
		return false;
	}
	setName("HUD");
	Session = InSession;

	BuildTopBar();
	BuildPlayerPanel();
	OnScreenLayoutChanged(this, [this](const model::ScreenLayout& InLayout)
		{ Relayout(InLayout); });

	scheduleUpdate();
	update(0.0f);
	return true;
}

cocos2d::Label* Hud::AddLabel(Node* const InParent, const cocos2d::Vec2& InPosition, const float InFontSize, const cocos2d::Vec2& InAnchor)
{
	auto CurrentLabel{ widgets::CreateLabel("", InFontSize) };
	CurrentLabel->setAnchorPoint(InAnchor);
	CurrentLabel->setPosition(InPosition);
	InParent->addChild(CurrentLabel, 1);
	return CurrentLabel;
}

cocos2d::Sprite* Hud::CreateIcon(const std::string& InFrame, const cocos2d::Color3B& InColor, const float InSize)
{
	auto CurrentSprite{ widgets::CreateFrameSprite(InFrame) };
	if (!CurrentSprite)
	{
		return cocos2d::Sprite::create();
	}
	CurrentSprite->setColor(InColor);
	CurrentSprite->setScale(InSize / std::max(1.0f, std::max(CurrentSprite->getContentSize().width, CurrentSprite->getContentSize().height)));
	return CurrentSprite;
}

cocos2d::Node* Hud::CreateAbilityIcon(const Ability& InAbility, const float InSize)
{
	return CreateIcon(InAbility.GetIconFrame(), view::cocos::ToCocos3B(InAbility.GetIconColor()), InSize);
}

// ---------------------------------------------------------------- top bar

void Hud::BuildTopBar()
{
	Top = Node::create();
	addChild(Top);
	TopBackground = cocos2d::DrawNode::create();
	Top->addChild(TopBackground);

	const float Y{ (TopHudHeight - Layout().BandBorder) / 2 };
	LevelLabel = AddLabel(Top, cocos2d::Vec2(Layout().TopPadding, Y), Layout().TopFontSize);
	LevelLabel->setColor(widgets::colors::Accent());
	WaveLabel = AddLabel(Top, cocos2d::Vec2(Layout().WaveX, Y), Layout().TopFontSize);
	EnemiesLabel = AddLabel(Top, cocos2d::Vec2(Layout().EnemiesX, Y), Layout().TopSmallFontSize);
	EnemiesLabel->setColor(widgets::colors::TextDim());
	EnemiesBar = WidgetFactory::Create(ids::widgets::HudEnemiesBar);
	EnemiesBar->setPosition(Layout().EnemiesBarX + EnemiesBar->getContentSize().width / 2, Y);
	Top->addChild(EnemiesBar);
	ScoreLabel = AddLabel(Top, cocos2d::Vec2(DesignWidth - Layout().TopPadding, Y), Layout().TopFontSize, cocos2d::Vec2(1.0f, 0.5f));
	ScoreLabel->setColor(widgets::colors::Accent());

	if (Session)
	{
		LevelLabel->setString(Session->LevelName);
	}
}

void Hud::UpdateTopBar()
{
	if (!Session)
	{
		return;
	}

	const std::string CurrentWave{ Session->WaveCount > 1
									   ? Text("WAVE_WORD") + " " + std::to_string(Session->WaveNumber) + "/" + std::to_string(Session->WaveCount)
									   : "" };
	if (CurrentWave != ShownWave)
	{
		ShownWave = CurrentWave;
		WaveLabel->setString(CurrentWave);
	}

	const std::string CurrentEnemies{ Text("HUD_ENEMIES") + " " + std::to_string(Session->Defeated) + "/" + std::to_string(Session->TotalEnemies) };
	if (CurrentEnemies != ShownEnemies)
	{
		ShownEnemies = CurrentEnemies;
		EnemiesLabel->setString(CurrentEnemies);
	}
	const int Percent{ Session->TotalEnemies > 0 ? 100 * Session->Defeated / Session->TotalEnemies : 0 };
	if (Percent != ShownEnemiesPercent)
	{
		ShownEnemiesPercent = Percent;
		EnemiesBar->SetPartFraction("bar", Percent / 100.0f);
	}

	const std::string CurrentScore{ Text("HUD_SCORE") + " " + std::to_string(Session->Score)
									+ "     " + Text("HUD_COINS") + " " + std::to_string(Session->Coins) };
	if (CurrentScore != ShownScore)
	{
		ShownScore = CurrentScore;
		ScoreLabel->setString(CurrentScore);
	}
}

// ----------------------------------------------------------- player panel

void Hud::BuildPlayerPanel()
{
	Panel = Node::create();
	addChild(Panel);
	PanelBackground = cocos2d::DrawNode::create();
	Panel->addChild(PanelBackground);
	BuildPanel(Panels[0], 0);
	BuildPanel(Panels[1], SecondSlot);

	// Alone, with a pad nobody holds: how a second player gets in.
	JoinHint = AddLabel(Panel, cocos2d::Vec2::ZERO, Layout().StatsFontSize, cocos2d::Vec2(1.0f, 0.5f));
	static_cast<cocos2d::Label*>(JoinHint)->setString(Text("COOP_HINT_JOIN"));
	static_cast<cocos2d::Label*>(JoinHint)->setColor(widgets::colors::TextDim());
	JoinHint->setVisible(false);
}

float Hud::PanelX(const PlayerPanel& InPanel, const float InX) const
{
	return InPanel.Index == 0 ? InX : PanelBoxWidth - InX;
}

void Hud::BuildPanel(PlayerPanel& OutPanel, const std::size_t InIndex)
{
	OutPanel.Index = InIndex;
	OutPanel.Root = Node::create();
	Panel->addChild(OutPanel.Root, 1);
	const bool bMirror{ InIndex != 0 };
	const float Height{ BottomHudHeight - Layout().BandBorder };

	const cocos2d::Color3B Color{ SlotAccent(InIndex) };
	const cocos2d::Color4F Edge(Color.r / 255.0f, Color.g / 255.0f, Color.b / 255.0f, 1.0f);
	const cocos2d::Color4F Own{ bMirror ? Edge : Paint(Layout().Colors.HealthColor) };
	auto Stripe{ cocos2d::DrawNode::create() };
	const float StripeX{ bMirror ? PanelBoxWidth - 4.0f : 0.0f };
	Stripe->drawSolidRect(cocos2d::Vec2(StripeX, 0.0f), cocos2d::Vec2(StripeX + 4.0f, Height), Own);
	OutPanel.Root->addChild(Stripe);
	OutPanel.Edge = Stripe;

	const cocos2d::Vec2 PortraitCenter(PanelX(OutPanel, Layout().PortraitX + Layout().PortraitSize / 2), Height / 2);
	auto Frame{ cocos2d::DrawNode::create() };
	Frame->setPosition(PortraitCenter);
	DrawSlotFrame(Frame, Layout().PortraitSize, bMirror ? Edge : Paint(Layout().Colors.PanelBorder));
	OutPanel.Root->addChild(Frame);
	OutPanel.Portrait = Node::create();
	OutPanel.Portrait->setName(InIndex == 0 ? "HUD_PLAYER_1_PORTRAIT" : "HUD_PLAYER_2_PORTRAIT");
	OutPanel.Portrait->setPosition(PortraitCenter);
	OutPanel.PortraitTrackLeft = CreateIcon("player_tank_track_left_1", cocos2d::Color3B::WHITE,
		Layout().PortraitSize - Layout().PortraitInset);
	OutPanel.PortraitTrackLeft->setName(InIndex == 0 ? "HUD_PLAYER_1_PORTRAIT_TRACK_LEFT" : "HUD_PLAYER_2_PORTRAIT_TRACK_LEFT");
	OutPanel.Portrait->addChild(OutPanel.PortraitTrackLeft);
	OutPanel.PortraitTrackRight = CreateIcon("player_tank_track_right_1", cocos2d::Color3B::WHITE,
		Layout().PortraitSize - Layout().PortraitInset);
	OutPanel.PortraitTrackRight->setName(InIndex == 0 ? "HUD_PLAYER_1_PORTRAIT_TRACK_RIGHT" : "HUD_PLAYER_2_PORTRAIT_TRACK_RIGHT");
	OutPanel.Portrait->addChild(OutPanel.PortraitTrackRight);
	OutPanel.PortraitHull = CreateIcon("player_tank_hull", cocos2d::Color3B::WHITE,
		Layout().PortraitSize - Layout().PortraitInset);
	OutPanel.PortraitHull->setName(InIndex == 0 ? "HUD_PLAYER_1_PORTRAIT_HULL" : "HUD_PLAYER_2_PORTRAIT_HULL");
	OutPanel.Portrait->addChild(OutPanel.PortraitHull);
	OutPanel.PortraitTurret = CreateIcon("player_tank_turret", cocos2d::Color3B::WHITE,
		Layout().PortraitSize - Layout().PortraitInset);
	OutPanel.PortraitTurret->setName(InIndex == 0 ? "HUD_PLAYER_1_PORTRAIT_TURRET" : "HUD_PLAYER_2_PORTRAIT_TURRET");
	OutPanel.Portrait->addChild(OutPanel.PortraitTurret, 1);
	OutPanel.Root->addChild(OutPanel.Portrait, 1);
	OutPanel.Tag = AddLabel(OutPanel.Root, cocos2d::Vec2(PortraitCenter.x, Height - 2.0f), 15.0f, cocos2d::Vec2(0.5f, 1.0f));
	OutPanel.Tag->setString("P" + std::to_string(InIndex + 1));
	OutPanel.Tag->setColor(bMirror ? Color : widgets::colors::Accent());

	const auto AddBar = [this, &OutPanel](const std::string_view InWidget, const float InBottom) -> LayoutWidget*
	{
		LayoutWidget* const NewBar = WidgetFactory::Create(InWidget);
		const cocos2d::Size Size{ NewBar->getContentSize() };
		NewBar->setPosition(PanelX(OutPanel, Layout().BarsX + Size.width / 2), InBottom + Size.height / 2);
		if (cocos2d::Label* const Caption = NewBar->FindLabel("text"))
		{
			widgets::AddOutline(Caption);
		}
		OutPanel.Root->addChild(NewBar, 1);
		return NewBar;
	};
	OutPanel.Health = AddBar(ids::widgets::HudHealthBar, Layout().HealthY);
	OutPanel.Ammo = AddBar(ids::widgets::HudAmmoBar, Layout().AmmoY);
	OutPanel.Reload = AddBar(ids::widgets::HudReloadBar, Layout().ReloadY);
	OutPanel.Stats = AddLabel(OutPanel.Root, cocos2d::Vec2(PanelX(OutPanel, Layout().BarsX), Layout().StatsY), Layout().StatsFontSize,
		cocos2d::Vec2(bMirror ? 1.0f : 0.0f, 0.5f));
	OutPanel.Stats->setColor(widgets::colors::TextDim());

	OutPanel.SlotsRoot = Node::create();
	OutPanel.Root->addChild(OutPanel.SlotsRoot, 2);

	// A lost pad greys the panel; the slot waits for it.
	auto Shade{ cocos2d::DrawNode::create() };
	Shade->drawSolidRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(PanelBoxWidth, Height), cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.6f));
	Shade->setVisible(false);
	OutPanel.Root->addChild(Shade, 10);
	OutPanel.Shade = Shade;
	OutPanel.Root->setVisible(InIndex == 0);
}

void Hud::DrawBand(cocos2d::DrawNode* const InNode, const float InWidth, const float InHeight)
{
	InNode->clear();
	InNode->drawSolidRect(cocos2d::Vec2(0, 0), cocos2d::Vec2(InWidth, InHeight), Paint(Layout().Colors.PanelFill));
	InNode->drawSolidRect(cocos2d::Vec2(0, InHeight - Layout().BandBorder), cocos2d::Vec2(InWidth, InHeight), Paint(Layout().Colors.PanelBorder));
}

void Hud::Relayout(const model::ScreenLayout& InLayout)
{
	const float Width{ InLayout.GetVisibleSize().X };
	Top->setPosition(ToCocos(InLayout.Place(Layout().TopAnchor, model::Vec2f(0.0f, -TopHudHeight))));
	DrawBand(TopBackground, Width, TopHudHeight);
	ScoreLabel->setPositionX(Width - Layout().TopPadding);

	Panel->setPosition(ToCocos(InLayout.GetAnchor(Layout().PanelAnchor)));
	DrawBand(PanelBackground, Width, BottomHudHeight);
	Panels[1].Root->setPosition(Width - PanelBoxWidth, 0.0f);
	JoinHint->setPosition(Width - Layout().PortraitX, (BottomHudHeight - Layout().BandBorder) / 2);
}

void Hud::BuildSlots(PlayerPanel& InPanel, Vehicle& InPlayer)
{
	InPanel.bSlotsBuilt = true;

	const float Y{ (BottomHudHeight - Layout().BandBorder) / 2 - Layout().SlotsOffsetY };
	const InputManager& Input{ GameContext::Get<InputManager>() };
	const auto LabelOf = [&Input, &InPanel](const model::InputAction InAction)
	{ return Input.GetButtonLabel(model::InputContext::Gameplay, InAction, InPanel.Index); };
	const auto IconOf = [&Input, &InPanel](const model::InputAction InAction)
	{ return Input.GetButtonIcon(model::InputContext::Gameplay, InAction, InPanel.Index); };
	const std::string FireKey{ LabelOf(model::InputAction::Fire) };
	const std::string AbilityKey{ LabelOf(model::InputAction::Ability1) };
	const std::string SlowKey{ LabelOf(model::InputAction::SlowMotion) };
	const std::string SwitchKeyText{ LabelOf(model::InputAction::SwitchWeapon) };
	const std::string FireIcon{ IconOf(model::InputAction::Fire) };
	const std::string AbilityIcon{ IconOf(model::InputAction::Ability1) };
	const std::string SlowIcon{ IconOf(model::InputAction::SlowMotion) };
	const std::string SwitchIcon{ IconOf(model::InputAction::SwitchWeapon) };

	// Alone, the slots sit in the middle as ever; with two players each panel keeps its own beside its bars.
	const float BarsRight{ Layout().BarsX + InPanel.Health->getContentSize().width };
	const float First{ InPanel.bSlotsBeside ? BarsRight + 8.0f + Layout().SlotSize / 2 : Layout().SlotsX };
	const size_t Count{ std::min(InPlayer.GetAbilityCount(), static_cast<size_t>(std::max(0, Layout().MaxSlots))) };
	float Scale{ 1.0f };
	if (InPanel.bSlotsBeside && Count > 0)
	{
		const float Needed{ Layout().SlotSize + (Count - 1) * Layout().SlotStep };
		Scale = std::min(1.0f, (PanelBoxWidth - BarsRight - 12.0f) / Needed);
	}
	const float Origin{ InPanel.bSlotsBeside ? First - Layout().SlotSize / 2 * (1.0f - Scale) : First };
	for (size_t Index = 0; Index < Count; ++Index)
	{
		const Ability* CurrentAbility{ InPlayer.GetAbility(Index) };

		auto CurrentRoot{ Node::create() };
		CurrentRoot->setPosition(PanelX(InPanel, Origin + Index * Layout().SlotStep * Scale), Y);
		CurrentRoot->setScale(Scale);
		InPanel.SlotsRoot->addChild(CurrentRoot);

		auto CurrentFrame{ cocos2d::DrawNode::create() };
		DrawSlotFrame(CurrentFrame, Layout().SlotSize, Paint(Layout().Colors.PanelBorder));
		CurrentRoot->addChild(CurrentFrame);

		Slot CurrentSlot;
		CurrentSlot.Root = CurrentRoot;
		CurrentSlot.Icon = CreateAbilityIcon(*CurrentAbility, Layout().SlotIconSize);
		CurrentSlot.ShownIcon = CurrentAbility->GetIconFrame();
		CurrentSlot.Icon->setPosition(0, Layout().SlotIconOffsetY);
		CurrentRoot->addChild(CurrentSlot.Icon, 1);

		if (Index == 0 && InPlayer.GetWeaponCount() > 1)
		{
			if (auto SwitchButton = CreateSwitchButton(InPanel.Index, SwitchKeyText, SwitchIcon))
			{
				SwitchButton->setPosition(0, Layout().SlotSize / 2 + SwitchButton->getContentSize().height / 2);
				CurrentRoot->addChild(SwitchButton, 5);
			}
		}

		CurrentSlot.Cooldown = cocos2d::DrawNode::create();
		CurrentRoot->addChild(CurrentSlot.Cooldown, 2);

		// Slot 0 is the primary ability (fire), the rest are used with the ability action.
		const bool bSlow{ InPlayer.GetAbilityButton(Index) == "slow_motion" };
		const std::string& HotkeyText{ Index == 0 ? FireKey : bSlow ? SlowKey
																	: AbilityKey };
		const std::string& HotkeyIcon{ Index == 0 ? FireIcon : bSlow ? SlowIcon
																	 : AbilityIcon };
		if (auto Hotkey = WidgetFactory::CreateKeycap(HotkeyText, HotkeyIcon))
		{
			Hotkey->setPosition(0, -Layout().SlotSize / 2 + Layout().KeyInsetY + Hotkey->getContentSize().height / 2);
			CurrentRoot->addChild(Hotkey, 4);
		}

		CurrentSlot.Timer = widgets::CreateLabel("", Layout().TimerFontSize);
		widgets::AddOutline(CurrentSlot.Timer);
		CurrentRoot->addChild(CurrentSlot.Timer, 3);

		InPanel.Slots.PushBack(CurrentSlot);
	}
}

widgets::Button* Hud::CreateSwitchButton(const std::size_t InPlayer, const std::string& InKeyText, const std::string& InKeyIcon)
{
	LayoutWidget* const Bar = WidgetFactory::Create(ids::widgets::SwitchBar);
	if (!Bar)
	{
		return nullptr;
	}
	WidgetFactory::SetKeycap(Bar->FindWidget("key"), InKeyText, InKeyIcon);
	auto Result = widgets::Button::create("", Bar->getContentSize(), [InPlayer]()
		{
		auto Player = GameContext::GetPlayer(InPlayer);
		if (Player)
		{
			Player->OnCommandReceived(GameCommand(ECommandType::SwitchWeapon));
		} });
	Result->addChild(Bar, 2);
	return Result;
}

void Hud::UpdatePanel(PlayerPanel& InPanel, Vehicle* const InPlayer)
{
	const model::TankSlotColors& Slot{ SlotColors(InPlayer ? static_cast<std::size_t>(InPlayer->GetColorSlot()) : InPanel.Index) };
	UpdatePortrait(InPanel, InPlayer ? model::WithFallback(InPlayer->GetColors(), Slot) : Slot);

	// Health
	const int CurrentHealth{ InPlayer ? InPlayer->GetHealth() : 0 };
	const int CurrentMaxHealth{ InPlayer ? InPlayer->GetMaxHealth() : 1 };
	const std::string HealthText{ Text("HUD_HEALTH") + "  " + std::to_string(CurrentHealth) + " / " + std::to_string(CurrentMaxHealth) };
	const int HealthPercent{ 100 * CurrentHealth / std::max(1, CurrentMaxHealth) };
	if (HealthText != InPanel.ShownHealth)
	{
		InPanel.ShownHealth = HealthText;
		InPanel.Health->SetText("text", HealthText);
	}

	if (HealthPercent != InPanel.ShownHealthPercent)
	{
		InPanel.ShownHealthPercent = HealthPercent;
		InPanel.Health->SetPartFraction("bar", HealthPercent / 100.0f);
		InPanel.Health->SetPartFillColor("bar", HealthPercent <= Layout().HealthLowPercent ? Layout().Colors.HealthLowColor : Layout().Colors.HealthColor);
	}

	// Ammo
	const bool bFreeWeapon{ InPlayer && !InPlayer->GetActiveWeapon().bUsesAmmo };
	const bool bUnlimited{ InPlayer && (InPlayer->HasUnlimitedAmmo() || bFreeWeapon) };
	const int CurrentAmmo{ InPlayer ? InPlayer->GetAmmo() : 0 };
	const int MaxAmmo{ InPlayer ? InPlayer->GetMaxAmmo() : 0 };
	const std::string AmmoTitle{ bFreeWeapon ? Text(std::string(InPlayer->GetActiveWeapon().NameKey.View())) : Text("HUD_AMMO") };
	const std::string AmmoText{ AmmoTitle + "  " + (bUnlimited ? std::string("INF") : std::to_string(CurrentAmmo) + " / " + std::to_string(MaxAmmo)) };
	if (AmmoText != InPanel.ShownAmmo)
	{
		InPanel.ShownAmmo = AmmoText;
		InPanel.Ammo->SetText("text", AmmoText);
	}
	const int AmmoPercent{ bUnlimited ? 100 : (MaxAmmo > 0 ? 100 * CurrentAmmo / MaxAmmo : 0) };
	if (AmmoPercent != InPanel.ShownAmmoPercent)
	{
		InPanel.ShownAmmoPercent = AmmoPercent;
		InPanel.Ammo->SetPartFraction("bar", AmmoPercent / 100.0f);
		InPanel.Ammo->SetPartFillColor("bar", CurrentAmmo == 0 && !bUnlimited ? Layout().Colors.AmmoEmptyColor : Layout().Colors.AmmoColor);
	}

	// Reload
	const int Reload{ InPlayer ? static_cast<int>(InPlayer->GetReloadProgress() * 100) : 0 };
	if (Reload != InPanel.ShownReloadPercent)
	{
		InPanel.ShownReloadPercent = Reload;
		InPanel.Reload->SetPartFraction("bar", Reload / 100.0f);
	}

	// Stats
	std::string CurrentStats;
	if (InPlayer)
	{
		CurrentStats = Text("HUD_ARMOR") + " " + std::to_string(InPlayer->GetArmor())
					   + "     " + Text("HUD_DAMAGE") + " " + std::to_string(InPlayer->GetDamage())
					   + "     " + Text("HUD_SPEED") + " " + std::to_string(InPlayer->GetStats().GetInt(model::StatType::Speed));
	}
	if (CurrentStats != InPanel.ShownStats)
	{
		InPanel.ShownStats = CurrentStats;
		InPanel.Stats->setString(CurrentStats);
	}
}

void Hud::UpdatePortrait(PlayerPanel& InPanel, const model::TankSlotColors& InColors)
{
	SpriteLight& Light{ GameContext::Get<SpriteLight>() };
	Light.ApplyRecolor(*InPanel.PortraitHull, InColors.bHull ? &InColors.Hull : nullptr);
	Light.ApplyRecolor(*InPanel.PortraitTurret, InColors.bTurret ? &InColors.Turret : nullptr);
}

void Hud::UpdateSlots(PlayerPanel& InPanel, Vehicle* const InPlayer, const bool bInTwoPlayers)
{
	const InputManager& Input{ GameContext::Get<InputManager>() };
	const model::InputDevice Device{ Input.GetLastDevice(InPanel.Index) };
	const model::PadFamily Family{ Input.GetPadFamily() };
	if (InPanel.bSlotsBuilt && (Device != InPanel.ShownDevice || Family != InPanel.ShownFamily || bInTwoPlayers != InPanel.bSlotsBeside))
	{
		InPanel.SlotsRoot->removeAllChildren();
		InPanel.Slots.Clear();
		InPanel.bSlotsBuilt = false;
	}
	if (InPlayer && !InPanel.bSlotsBuilt)
	{
		InPanel.ShownDevice = Device;
		InPanel.ShownFamily = Family;
		InPanel.bSlotsBeside = bInTwoPlayers;
		BuildSlots(InPanel, *InPlayer);
	}

	for (size_t Index = 0; Index < InPanel.Slots.Size(); ++Index)
	{
		Slot& CurrentSlot{ InPanel.Slots[Index] };
		const Ability* CurrentAbility{ InPlayer ? InPlayer->GetAbility(Index) : nullptr };
		if (!CurrentAbility)
		{
			continue;
		}

		if (CurrentAbility->GetIconFrame() != CurrentSlot.ShownIcon)
		{
			CurrentSlot.ShownIcon = CurrentAbility->GetIconFrame();
			CurrentSlot.Icon->removeFromParent();
			CurrentSlot.Icon = CreateAbilityIcon(*CurrentAbility, Layout().SlotIconSize);
			CurrentSlot.Icon->setPosition(0, Layout().SlotIconOffsetY);
			CurrentSlot.Root->addChild(CurrentSlot.Icon, 1);
		}

		const float CurrentRemaining{ CurrentAbility->GetCooldownRemaining() };
		const int Ready{ static_cast<int>(CurrentAbility->GetReadiness() * 100) };
		if (Ready != CurrentSlot.ShownCooldown)
		{
			CurrentSlot.ShownCooldown = Ready;
			// The dark shade covers the part of the icon that is still recharging.
			CurrentSlot.Cooldown->clear();
			if (Ready < 100)
			{
				const float CurrentHeight{ Layout().SlotSize * (1.0f - Ready / 100.0f) };
				CurrentSlot.Cooldown->drawSolidRect(cocos2d::Vec2(-Layout().SlotSize / 2 + Layout().FrameBorder, Layout().SlotSize / 2 - Layout().FrameBorder - CurrentHeight),
					cocos2d::Vec2(Layout().SlotSize / 2 - Layout().FrameBorder, Layout().SlotSize / 2 - Layout().FrameBorder), Paint(Layout().Colors.CooldownShade));
			}
		}

		const int Seconds{ CurrentRemaining > Layout().TimerMinSeconds ? static_cast<int>(std::ceil(CurrentRemaining)) : 0 };
		if (Seconds != CurrentSlot.ShownSeconds)
		{
			CurrentSlot.ShownSeconds = Seconds;
			// Only long cooldowns get a number; the fire button just shows the shade.
			CurrentSlot.Timer->setString(Seconds > 1 || (Index > 0 && Seconds > 0) ? std::to_string(Seconds) : "");
		}
	}
}

void Hud::update(float /*InDelta*/)
{
	UpdateTopBar();

	Vehicle* const First = GameContext::GetPlayer();
	Vehicle* Second{ GameContext::GetPlayer(SecondSlot) };
	Second = Second && !Second->IsDestroying() ? Second : nullptr;
	const InputManager& Input{ GameContext::Get<InputManager>() };
	const bool bTwo{ Second != nullptr };

	Panels[1].Root->setVisible(bTwo);
	Panels[0].Tag->setVisible(bTwo);
	Panels[0].Edge->setVisible(bTwo);
	UpdatePanel(Panels[0], First);
	UpdateSlots(Panels[0], First, bTwo);
	if (bTwo)
	{
		UpdatePanel(Panels[1], Second);
		UpdateSlots(Panels[1], Second, true);
		Panels[1].Shade->setVisible(Input.IsSlotSuspended(SecondSlot));
	}
	JoinHint->setVisible(!bTwo && Input.IsJoinDuringPlay() && Input.HasSparePad());
}

} // namespace game::view::cocos
