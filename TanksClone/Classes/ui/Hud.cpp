#include "ui/Hud.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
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

	/** The slot the second panel shows. */
	constexpr std::size_t SecondSlot = 1;

	/** Player 2's block ("second_panel" in ui/hud.json): how wide it is and where its parts sit. */
	struct SecondLook
	{
		float Width = 290.0f;
		float BarWidth = 180.0f;
		float BarsX = 96.0f;
		float PortraitSize = 64.0f;
		float HealthY = 74.0f;
		float AmmoY = 54.0f;
		float ReloadY = 44.0f;
		float KeysY = 20.0f;
		float KeyIconSize = 26.0f;
	};

	const SecondLook& GetSecondLook()
	{
		static const SecondLook Look = []()
		{
			SecondLook Result;
			if (const model::IConfigNode* const Node = config_refs::GetConfig(ids::configs::UiHud).FindChild("second_panel"))
			{
				Result.Width = Node->GetValueOr("width", Result.Width);
				Result.BarWidth = Node->GetValueOr("bar_width", Result.BarWidth);
				Result.BarsX = Node->GetValueOr("bars_x", Result.BarsX);
				Result.PortraitSize = Node->GetValueOr("portrait_size", Result.PortraitSize);
				Result.HealthY = Node->GetValueOr("health_y", Result.HealthY);
				Result.AmmoY = Node->GetValueOr("ammo_y", Result.AmmoY);
				Result.ReloadY = Node->GetValueOr("reload_y", Result.ReloadY);
				Result.KeysY = Node->GetValueOr("keys_y", Result.KeysY);
				Result.KeyIconSize = Node->GetValueOr("key_icon_size", Result.KeyIconSize);
			}
			return Result;
		}();
		return Look;
	}

	/** The colour of a player slot: its tank's turret colour, so the panel and the tank agree (red when the look config has none). */
	cocos2d::Color3B SlotColor(const std::size_t InSlot)
	{
		model::Color Turret(224, 68, 60);
		if (const model::IConfigNode* const Slots = config_refs::GetConfig(ids::configs::TankLook).FindChild("slots"); Slots && Slots->GetItemCount() > InSlot)
		{
			if (const model::IConfigNode* const Entry = Slots->GetItem(InSlot))
			{
				Entry->TryRead("turret", Turret);
			}
		}
		return ToCocos3B(Turret);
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
	Hud* NewHud = new (std::nothrow) Hud();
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
	auto CurrentLabel = widgets::CreateLabel("", InFontSize);
	CurrentLabel->setAnchorPoint(InAnchor);
	CurrentLabel->setPosition(InPosition);
	InParent->addChild(CurrentLabel, 1);
	return CurrentLabel;
}

cocos2d::Sprite* Hud::CreateIcon(const std::string& InFrame, const cocos2d::Color3B& InColor, const float InSize)
{
	auto CurrentSprite = widgets::CreateFrameSprite(InFrame);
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

	const float Y = (TopHudHeight - Layout().BandBorder) / 2;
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

	const std::string CurrentWave = Session->WaveCount > 1
										? Text("WAVE_WORD") + " " + std::to_string(Session->WaveNumber) + "/" + std::to_string(Session->WaveCount)
										: "";
	if (CurrentWave != ShownWave)
	{
		ShownWave = CurrentWave;
		WaveLabel->setString(CurrentWave);
	}

	const std::string CurrentEnemies = Text("HUD_ENEMIES") + " " + std::to_string(Session->Defeated) + "/" + std::to_string(Session->TotalEnemies);
	if (CurrentEnemies != ShownEnemies)
	{
		ShownEnemies = CurrentEnemies;
		EnemiesLabel->setString(CurrentEnemies);
	}
	const int Percent = Session->TotalEnemies > 0 ? 100 * Session->Defeated / Session->TotalEnemies : 0;
	if (Percent != ShownEnemiesPercent)
	{
		ShownEnemiesPercent = Percent;
		EnemiesBar->SetPartFraction("bar", Percent / 100.0f);
	}

	const std::string CurrentScore = Text("HUD_SCORE") + " " + std::to_string(Session->Score)
									 + "     " + Text("HUD_COINS") + " " + std::to_string(Session->Coins);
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

	// Portrait
	const cocos2d::Vec2 PortraitCenter(Layout().PortraitX + Layout().PortraitSize / 2, (BottomHudHeight - Layout().BandBorder) / 2);
	auto CurrentFrame = cocos2d::DrawNode::create();
	CurrentFrame->setPosition(PortraitCenter);
	DrawSlotFrame(CurrentFrame, Layout().PortraitSize, Paint(Layout().Colors.PanelBorder));
	Panel->addChild(CurrentFrame);
	auto Portrait = CreateIcon("player_tank", cocos2d::Color3B::WHITE, Layout().PortraitSize - Layout().PortraitInset);
	Portrait->setPosition(PortraitCenter);
	Panel->addChild(Portrait, 1);

	// Bars and stats
	const auto AddBar = [this](const std::string_view InWidget, const float InBottom) -> LayoutWidget*
	{
		LayoutWidget* const NewBar = WidgetFactory::Create(InWidget);
		NewBar->setPosition(Layout().BarsX + NewBar->getContentSize().width / 2, InBottom + NewBar->getContentSize().height / 2);
		Panel->addChild(NewBar, 1);
		return NewBar;
	};
	HealthBar = AddBar(ids::widgets::HudHealthBar, Layout().HealthY);
	AmmoBar = AddBar(ids::widgets::HudAmmoBar, Layout().AmmoY);
	ReloadBar = AddBar(ids::widgets::HudReloadBar, Layout().ReloadY);
	StatsLabel = AddLabel(Panel, cocos2d::Vec2(Layout().BarsX, Layout().StatsY), Layout().StatsFontSize);
	StatsLabel->setColor(widgets::colors::TextDim());

	SlotsRoot = Node::create();
	Panel->addChild(SlotsRoot);
	BuildSecondPanel();
}

void Hud::BuildSecondPanel()
{
	const cocos2d::Color3B Color = SlotColor(SecondSlot);
	const cocos2d::Color4F Edge(Color.r / 255.0f, Color.g / 255.0f, Color.b / 255.0f, 1.0f);
	const float Height = BottomHudHeight - Layout().BandBorder;
	Second.Root = Node::create();
	Second.Root->setVisible(false);
	Panel->addChild(Second.Root, 2);

	// The block covers the band behind it and starts with an edge in the player's colour: the separator from player 1's panel.
	auto Back = cocos2d::DrawNode::create();
	Back->drawSolidRect(cocos2d::Vec2(0, 0), cocos2d::Vec2(GetSecondLook().Width, Height), Paint(Layout().Colors.PanelFill));
	Back->drawSolidRect(cocos2d::Vec2(0, 0), cocos2d::Vec2(4.0f, Height), Edge);
	Second.Root->addChild(Back);

	const float PortraitSize = GetSecondLook().PortraitSize;
	const cocos2d::Vec2 PortraitCenter(20.0f + PortraitSize / 2, Height / 2);
	auto Frame = cocos2d::DrawNode::create();
	Frame->setPosition(PortraitCenter);
	DrawSlotFrame(Frame, PortraitSize, Edge);
	Second.Root->addChild(Frame);
	auto Portrait = CreateIcon("player_tank", cocos2d::Color3B::WHITE, PortraitSize - 14.0f);
	Portrait->setPosition(PortraitCenter);
	Second.Root->addChild(Portrait, 1);
	auto Tag = AddLabel(Second.Root, cocos2d::Vec2(PortraitCenter.x, Height - 8.0f), 15.0f, cocos2d::Vec2(0.5f, 1.0f));
	Tag->setString("P2");
	Tag->setColor(Color);

	const auto AddBar = [this](const std::string_view InWidget, const float InBottom) -> LayoutWidget*
	{
		LayoutWidget* const NewBar = WidgetFactory::Create(InWidget);
		const float Scale = GetSecondLook().BarWidth / std::max(1.0f, NewBar->getContentSize().width);
		NewBar->setScale(Scale);
		NewBar->setPosition(GetSecondLook().BarsX + GetSecondLook().BarWidth / 2, InBottom + NewBar->getContentSize().height * Scale / 2);
		Second.Root->addChild(NewBar, 1);
		return NewBar;
	};
	Second.Health = AddBar(ids::widgets::HudHealthBar, GetSecondLook().HealthY);
	Second.Ammo = AddBar(ids::widgets::HudAmmoBar, GetSecondLook().AmmoY);
	Second.Reload = AddBar(ids::widgets::HudReloadBar, GetSecondLook().ReloadY);
}

void Hud::BuildSecondKeys(Vehicle& InSecond)
{
	if (Second.Keys)
	{
		Second.Keys->removeFromParent();
	}
	Second.Keys = Node::create();
	Second.Root->addChild(Second.Keys, 2);
	Second.ShownDevice = GameContext::Get<InputManager>().GetLastDevice(SecondSlot);
	Second.ShownFamily = GameContext::Get<InputManager>().GetPadFamily();

	// The abilities of this player with the key of each on this player's own device: [icon][key] pairs, no words.
	const InputManager& Input = GameContext::Get<InputManager>();
	const float Y = GetSecondLook().KeysY;
	float X = GetSecondLook().BarsX;
	for (size_t Index = 0; Index < std::min<size_t>(InSecond.GetAbilityCount(), 3); ++Index)
	{
		const Ability* const CurrentAbility = InSecond.GetAbility(Index);
		const model::InputAction Action = Index == 0 ? model::InputAction::Fire : (InSecond.GetAbilityButton(Index) == "slow_motion" ? model::InputAction::SlowMotion : model::InputAction::Ability1);
		auto Icon = CreateAbilityIcon(*CurrentAbility, GetSecondLook().KeyIconSize);
		Icon->setPosition(X + 13.0f, Y);
		Second.Keys->addChild(Icon);
		if (auto Keycap = WidgetFactory::CreateKeycap(Input.GetButtonLabel(model::InputContext::Gameplay, Action, SecondSlot), Input.GetButtonIcon(model::InputContext::Gameplay, Action, SecondSlot)))
		{
			Keycap->setPosition(X + 30.0f + Keycap->getContentSize().width / 2, Y);
			Second.Keys->addChild(Keycap);
			X += 30.0f + Keycap->getContentSize().width + 14.0f;
		}
	}
}

void Hud::UpdateSecondPanel(Vehicle* const InSecond)
{
	Second.Root->setVisible(InSecond != nullptr);
	if (!InSecond)
	{
		Second.ShownDevice = model::InputDevice::Keyboard;
		if (Second.Keys)
		{
			Second.Keys->removeFromParent();
			Second.Keys = nullptr;
		}
		return;
	}
	if (!Second.Keys || GameContext::Get<InputManager>().GetLastDevice(SecondSlot) != Second.ShownDevice || GameContext::Get<InputManager>().GetPadFamily() != Second.ShownFamily)
	{
		BuildSecondKeys(*InSecond);
	}

	const int Health = InSecond->GetHealth();
	const int MaxHealth = std::max(1, InSecond->GetMaxHealth());
	if (Health != Second.ShownHealthValue || MaxHealth != Second.ShownMaxHealth)
	{
		Second.ShownHealthValue = Health;
		Second.ShownMaxHealth = MaxHealth;
		Second.Health->SetText("text", Text("HUD_HEALTH") + "  " + std::to_string(Health) + " / " + std::to_string(MaxHealth));
	}
	const int HealthPercent = 100 * Health / MaxHealth;
	if (HealthPercent != Second.ShownHealthPercent)
	{
		Second.ShownHealthPercent = HealthPercent;
		Second.Health->SetPartFraction("bar", HealthPercent / 100.0f);
		Second.Health->SetPartFillColor("bar", HealthPercent <= Layout().HealthLowPercent ? Layout().Colors.HealthLowColor : Layout().Colors.HealthColor);
	}

	const bool bFreeWeapon = !InSecond->GetActiveWeapon().bUsesAmmo;
	const bool bUnlimited = InSecond->HasUnlimitedAmmo() || bFreeWeapon;
	const int Ammo = InSecond->GetAmmo();
	const int MaxAmmo = InSecond->GetMaxAmmo();
	const std::string AmmoTitle = bFreeWeapon ? Text(std::string(InSecond->GetActiveWeapon().NameKey.View())) : Text("HUD_AMMO");
	if (Ammo != Second.ShownAmmoValue || MaxAmmo != Second.ShownMaxAmmo || bUnlimited != Second.bShownUnlimited || AmmoTitle != Second.ShownAmmoTitle)
	{
		Second.ShownAmmoValue = Ammo;
		Second.ShownMaxAmmo = MaxAmmo;
		Second.bShownUnlimited = bUnlimited;
		Second.ShownAmmoTitle = AmmoTitle;
		Second.Ammo->SetText("text", AmmoTitle + "  " + (bUnlimited ? std::string("INF") : std::to_string(Ammo) + " / " + std::to_string(MaxAmmo)));
	}
	const int AmmoPercent = bUnlimited ? 100 : (MaxAmmo > 0 ? 100 * Ammo / MaxAmmo : 0);
	if (AmmoPercent != Second.ShownAmmoPercent)
	{
		Second.ShownAmmoPercent = AmmoPercent;
		Second.Ammo->SetPartFraction("bar", AmmoPercent / 100.0f);
		Second.Ammo->SetPartFillColor("bar", Ammo == 0 && !bUnlimited ? Layout().Colors.AmmoEmptyColor : Layout().Colors.AmmoColor);
	}

	const int Reload = static_cast<int>(InSecond->GetReloadProgress() * 100);
	if (Reload != Second.ShownReloadPercent)
	{
		Second.ShownReloadPercent = Reload;
		Second.Reload->SetPartFraction("bar", Reload / 100.0f);
	}
}

void Hud::DrawBand(cocos2d::DrawNode* const InNode, const float InWidth, const float InHeight)
{
	InNode->clear();
	InNode->drawSolidRect(cocos2d::Vec2(0, 0), cocos2d::Vec2(InWidth, InHeight), Paint(Layout().Colors.PanelFill));
	InNode->drawSolidRect(cocos2d::Vec2(0, InHeight - Layout().BandBorder), cocos2d::Vec2(InWidth, InHeight), Paint(Layout().Colors.PanelBorder));
}

void Hud::Relayout(const model::ScreenLayout& InLayout)
{
	const float Width = InLayout.GetVisibleSize().X;
	Top->setPosition(ToCocos(InLayout.Place(Layout().TopAnchor, model::Vec2f(0.0f, -TopHudHeight))));
	DrawBand(TopBackground, Width, TopHudHeight);
	ScoreLabel->setPositionX(Width - Layout().TopPadding);

	Panel->setPosition(ToCocos(InLayout.GetAnchor(Layout().PanelAnchor)));
	DrawBand(PanelBackground, Width, BottomHudHeight);
	SlotsRoot->setPositionX(InLayout.GetDesignOffset().X);
	Second.Root->setPosition(Width - GetSecondLook().Width, 0.0f);
}

void Hud::BuildSlots(Vehicle& InPlayer)
{
	bSlotsBuilt = true;

	const float Y = (BottomHudHeight - Layout().BandBorder) / 2 - Layout().SlotsOffsetY;
	const InputManager& Input = GameContext::Get<InputManager>();
	const std::string FireKey = Input.GetButtonLabel(model::InputContext::Gameplay, model::InputAction::Fire);
	const std::string AbilityKey = Input.GetButtonLabel(model::InputContext::Gameplay, model::InputAction::Ability1);
	const std::string SlowKey = Input.GetButtonLabel(model::InputContext::Gameplay, model::InputAction::SlowMotion);
	const std::string SwitchKeyText = Input.GetButtonLabel(model::InputContext::Gameplay, model::InputAction::SwitchWeapon);
	const auto IconOf = [&Input](const model::InputAction InAction)
	{ return Input.GetButtonIcon(model::InputContext::Gameplay, InAction); };
	const std::string FireIcon = IconOf(model::InputAction::Fire);
	const std::string AbilityIcon = IconOf(model::InputAction::Ability1);
	const std::string SlowIcon = IconOf(model::InputAction::SlowMotion);
	const std::string SwitchIcon = IconOf(model::InputAction::SwitchWeapon);
	for (size_t Index = 0; Index < std::min(InPlayer.GetAbilityCount(), static_cast<size_t>(std::max(0, Layout().MaxSlots))); ++Index)
	{
		const Ability* CurrentAbility = InPlayer.GetAbility(Index);

		auto CurrentRoot = Node::create();
		CurrentRoot->setPosition(Layout().SlotsX + Index * Layout().SlotStep, Y);
		SlotsRoot->addChild(CurrentRoot);

		auto CurrentFrame = cocos2d::DrawNode::create();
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
			if (auto SwitchButton = CreateSwitchButton(SwitchKeyText, SwitchIcon))
			{
				SwitchButton->setPosition(0, Layout().SlotSize / 2 + SwitchButton->getContentSize().height / 2);
				CurrentRoot->addChild(SwitchButton, 5);
			}
		}

		CurrentSlot.Cooldown = cocos2d::DrawNode::create();
		CurrentRoot->addChild(CurrentSlot.Cooldown, 2);

		// Slot 0 is the primary ability (fire), the rest are used with the ability action.
		const bool bSlow = InPlayer.GetAbilityButton(Index) == "slow_motion";
		const std::string& HotkeyText = Index == 0 ? FireKey : bSlow ? SlowKey : AbilityKey;
		const std::string& HotkeyIcon = Index == 0 ? FireIcon : bSlow ? SlowIcon : AbilityIcon;
		if (auto Hotkey = WidgetFactory::CreateKeycap(HotkeyText, HotkeyIcon))
		{
			Hotkey->setPosition(0, -Layout().SlotSize / 2 + Layout().KeyInsetY + Hotkey->getContentSize().height / 2);
			CurrentRoot->addChild(Hotkey, 4);
		}

		CurrentSlot.Timer = widgets::CreateLabel("", Layout().TimerFontSize);
		widgets::AddOutline(CurrentSlot.Timer);
		CurrentRoot->addChild(CurrentSlot.Timer, 3);

		Slots.PushBack(CurrentSlot);
	}
}

widgets::Button* Hud::CreateSwitchButton(const std::string& InKeyText, const std::string& InKeyIcon)
{
	LayoutWidget* const Bar = WidgetFactory::Create(ids::widgets::SwitchBar);
	if (!Bar)
	{
		return nullptr;
	}
	WidgetFactory::SetKeycap(Bar->FindWidget("key"), InKeyText, InKeyIcon);
	auto Result = widgets::Button::create("", Bar->getContentSize(), []()
		{
		auto Player = GameContext::GetPlayer();
		if (Player)
		{
			Player->OnCommandReceived(GameCommand(ECommandType::SwitchWeapon));
		} });
	Result->addChild(Bar, 2);
	return Result;
}

void Hud::UpdatePanel(Vehicle* const InPlayer)
{
	// Health
	const int CurrentHealth = InPlayer ? InPlayer->GetHealth() : 0;
	const int CurrentMaxHealth = InPlayer ? InPlayer->GetMaxHealth() : 1;
	const std::string HealthText = Text("HUD_HEALTH") + "  " + std::to_string(CurrentHealth) + " / " + std::to_string(CurrentMaxHealth);
	const int HealthPercent = 100 * CurrentHealth / std::max(1, CurrentMaxHealth);
	if (HealthText != ShownHealth)
	{
		ShownHealth = HealthText;
		HealthBar->SetText("text", HealthText);
	}
	if (HealthPercent != ShownHealthPercent)
	{
		ShownHealthPercent = HealthPercent;
		HealthBar->SetPartFraction("bar", HealthPercent / 100.0f);
		HealthBar->SetPartFillColor("bar", HealthPercent <= Layout().HealthLowPercent ? Layout().Colors.HealthLowColor : Layout().Colors.HealthColor);
	}

	// Ammo
	const bool bFreeWeapon = InPlayer && !InPlayer->GetActiveWeapon().bUsesAmmo;
	const bool bUnlimited = InPlayer && (InPlayer->HasUnlimitedAmmo() || bFreeWeapon);
	const int CurrentAmmo = InPlayer ? InPlayer->GetAmmo() : 0;
	const int MaxAmmo = InPlayer ? InPlayer->GetMaxAmmo() : 0;
	const std::string AmmoTitle = bFreeWeapon ? Text(std::string(InPlayer->GetActiveWeapon().NameKey.View())) : Text("HUD_AMMO");
	const std::string AmmoText = AmmoTitle + "  " + (bUnlimited ? std::string("INF") : std::to_string(CurrentAmmo) + " / " + std::to_string(MaxAmmo));
	if (AmmoText != ShownAmmo)
	{
		ShownAmmo = AmmoText;
		AmmoBar->SetText("text", AmmoText);
	}
	const int AmmoPercent = bUnlimited ? 100 : (MaxAmmo > 0 ? 100 * CurrentAmmo / MaxAmmo : 0);
	if (AmmoPercent != ShownAmmoPercent)
	{
		ShownAmmoPercent = AmmoPercent;
		AmmoBar->SetPartFraction("bar", AmmoPercent / 100.0f);
		AmmoBar->SetPartFillColor("bar", CurrentAmmo == 0 && !bUnlimited ? Layout().Colors.AmmoEmptyColor : Layout().Colors.AmmoColor);
	}

	// Reload
	const int Reload = InPlayer ? static_cast<int>(InPlayer->GetReloadProgress() * 100) : 0;
	if (Reload != ShownReloadPercent)
	{
		ShownReloadPercent = Reload;
		ReloadBar->SetPartFraction("bar", Reload / 100.0f);
	}

	// Stats
	std::string CurrentStats;
	if (InPlayer)
	{
		CurrentStats = Text("HUD_ARMOR") + " " + std::to_string(InPlayer->GetArmor())
					   + "     " + Text("HUD_DAMAGE") + " " + std::to_string(InPlayer->GetDamage())
					   + "     " + Text("HUD_SPEED") + " " + std::to_string(InPlayer->GetStats().GetInt(StatType::Speed));
	}
	if (CurrentStats != ShownStats)
	{
		ShownStats = CurrentStats;
		StatsLabel->setString(CurrentStats);
	}
}

void Hud::UpdateSlots(Vehicle* const InPlayer)
{
	const model::InputDevice Device = GameContext::Get<InputManager>().GetLastDevice();
	const model::PadFamily Family = GameContext::Get<InputManager>().GetPadFamily();
	if (bSlotsBuilt && (Device != SlotsDevice || Family != SlotsFamily))
	{
		SlotsRoot->removeAllChildren();
		Slots.Clear();
		bSlotsBuilt = false;
	}
	if (InPlayer && !bSlotsBuilt)
	{
		SlotsDevice = Device;
		SlotsFamily = Family;
		BuildSlots(*InPlayer);
	}

	for (size_t Index = 0; Index < Slots.Size(); ++Index)
	{
		Slot& CurrentSlot = Slots[Index];
		const Ability* CurrentAbility = InPlayer ? InPlayer->GetAbility(Index) : nullptr;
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

		const float CurrentRemaining = CurrentAbility->GetCooldownRemaining();
		const int Ready = static_cast<int>(CurrentAbility->GetReadiness() * 100);
		if (Ready != CurrentSlot.ShownCooldown)
		{
			CurrentSlot.ShownCooldown = Ready;
			// The dark shade covers the part of the icon that is still recharging.
			CurrentSlot.Cooldown->clear();
			if (Ready < 100)
			{
				const float CurrentHeight = Layout().SlotSize * (1.0f - Ready / 100.0f);
				CurrentSlot.Cooldown->drawSolidRect(cocos2d::Vec2(-Layout().SlotSize / 2 + Layout().FrameBorder, Layout().SlotSize / 2 - Layout().FrameBorder - CurrentHeight),
					cocos2d::Vec2(Layout().SlotSize / 2 - Layout().FrameBorder, Layout().SlotSize / 2 - Layout().FrameBorder), Paint(Layout().Colors.CooldownShade));
			}
		}

		const int Seconds = CurrentRemaining > Layout().TimerMinSeconds ? static_cast<int>(std::ceil(CurrentRemaining)) : 0;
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
	auto Player = GameContext::GetPlayer();

	UpdateTopBar();
	UpdatePanel(Player);
	UpdateSlots(Player);
	Vehicle* const SecondPlayer = GameContext::GetPlayer(SecondSlot);
	UpdateSecondPanel(SecondPlayer && !SecondPlayer->IsDestroying() ? SecondPlayer : nullptr);
}

} // namespace game::view::cocos
