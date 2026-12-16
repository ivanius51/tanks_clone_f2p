#include "scenes/menu/ProfileWindow.h"

#include <algorithm>
#include <cstdint>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/TankStateScript.h"
#include "model/render/TankColors.h"
#include "scenes/menu/TankPreview.h"
#include "services/ConfigRefs.h"
#include "services/InputManager.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "services/TankCondition.h"
#include "services/UiStyle.h"
#include "ui/ActionListener.h"
#include "ui/LayoutWidget.h"
#include "ui/TextInput.h"
#include "view/cocos/CocosObjectVisual.h"

namespace game::view::cocos
{

namespace
{
	constexpr float RowHeight{ 46.0f };
	constexpr float NameFontSize{ 22.0f };
	constexpr float SlideSeconds{ 0.22f };
	constexpr float SlideDistance{ 120.0f };
	/** A colour row is filled darker than its colour, so its caption stays readable. */
	constexpr float RowShade{ 0.55f };
	constexpr int PointerPriority{ -2 };
	constexpr int GuestColorSlot{ 1 };

	std::string Format(const char* const InId, const std::string& InValue)
	{
		std::string Result{ GameContext::Get<StringsManager>().GetString(InId) };
		if (const std::size_t At = Result.find("{0}"); At != std::string::npos)
		{
			Result.replace(At, 3, InValue);
		}
		return Result;
	}

	std::size_t CountCharacters(const std::string& InText)
	{
		return static_cast<std::size_t>(std::count_if(InText.begin(), InText.end(), [](const char InByte)
			{ return (static_cast<unsigned char>(InByte) & 0xC0) != 0x80; }));
	}

	model::TankColorPresets LoadPresets(const bool bInTurret)
	{
		const model::IConfigNode* const Colors{ config_refs::GetConfig(ids::configs::TankLook).FindChild(bInTurret ? "turret_colors" : "hull_colors") };
		return Colors ? model::TankColorPresets::FromNode(*Colors) : model::TankColorPresets{};
	}

	void ShowColor(widgets::Button& InRow, const char* const InTextId, const bool bInTurret, const model::TankSlotColors& InColors)
	{
		const model::TankColorPresets Presets{ LoadPresets(bInTurret) };
		const bool bSet{ bInTurret ? InColors.bTurret : InColors.bHull };
		const model::Color& Current{ bInTurret ? InColors.Turret : InColors.Hull };
		InRow.SetText(Format(InTextId, std::to_string(Presets.Find(bSet, Current) + 1) + "/" + std::to_string(Presets.GetChoiceCount())));
		if (!bSet)
		{
			InRow.ClearMainColor();
			return;
		}
		const auto Shade = [](const std::uint8_t InChannel)
		{ return static_cast<std::uint8_t>(static_cast<float>(InChannel) * RowShade); };
		InRow.SetMainColor(model::Color(Shade(Current.R), Shade(Current.G), Shade(Current.B)));
	}
}

widgets::Overlay* ProfileWindow::Create(const std::size_t InSeat, const CloseHandler& InOnClose)
{
	widgets::Overlay* const Host{ widgets::Overlay::CreateEmpty() };
	ProfileWindow* const Window{ new (std::nothrow) ProfileWindow() };
	if (!Host || !Window || !Window->init(InSeat, InOnClose))
	{
		delete Window;
		return nullptr;
	}
	Window->autorelease();
	Host->addChild(Window);
	return Host;
}

bool ProfileWindow::init(const std::size_t InSeat, const CloseHandler& InOnClose)
{
	if (!Node::init())
	{
		return false;
	}
	Seat = InSeat;
	OnClose = InOnClose;
	setName("PROFILE_WINDOW");
	if (Seat > 0)
	{
		GameContext::Get<ProfileManager>().EnsureSeatProfile(Seat);
	}
	Panel = LayoutWidget::Create(ids::widgets::ProfileWindow);
	if (!Panel)
	{
		return false;
	}
	Panel->SetText("title", GameContext::Get<StringsManager>().GetString("PROFILE_TITLE"));
	Panel->setPosition(DesignWidth / 2, DesignHeight / 2);
	addChild(Panel);

	// Added before the list, so it hears an action first.
	addChild(ActionListener::create([this](const model::InputEvent& InEvent)
		{
			if (!InEvent.bPressed)
			{
				return;
			}
			LastDevice = InEvent.Device;
			if (!InEvent.bRepeat && Typing && InEvent.Device == model::InputDevice::Gamepad)
			{
				Typing->Finish(true);
			} }));
	List = widgets::ButtonList::create();
	List->SetBelongsToOverlay(true);
	addChild(List);

	if (Seat > 0)
	{
		ProfileRow = AddRow([this]()
			{ StepProfile(1); });
		ProfileRow->SetRowMode(true);
		ProfileRow->SetControl(widgets::Button::Control::Choice, false);
		ProfileRow->SetAdjust([this](const int InDirection)
			{ StepProfile(InDirection); });
		NewRow = AddRow([this]()
			{ CreateProfile(); });
		NewRow->SetText(GameContext::Get<StringsManager>().GetString("PROFILE_NEW"));
	}
	NameRow = AddRow([this]()
		{ ActivateName(); });
	NameRow->SetRowMode(true);
	const auto AddColorRow = [this](const bool bInTurret)
	{
		widgets::Button* const Row{ AddRow([this, bInTurret]()
			{ StepColor(bInTurret, 1); }) };
		Row->SetRowMode(true);
		Row->SetControl(widgets::Button::Control::Choice, false);
		Row->SetAdjust([this, bInTurret](const int InDirection)
			{ StepColor(bInTurret, InDirection); });
		return Row;
	};
	TurretRow = AddColorRow(true);
	HullRow = AddColorRow(false);
	AddRow([this]()
		{ Close(); })
		->SetText(GameContext::Get<StringsManager>().GetString("MENU_BACK"));

	widgets::AddBackKeyHandler(this, [this]()
		{
			if (!bTyping)
			{
				Close();
			} }, true);

	addChild(widgets::CreateControlHints(true), 2);

	Refresh();
	ReplaceTank(0);
	scheduleUpdate();
	return true;
}

void ProfileWindow::onEnter()
{
	Node::onEnter();
	// A click or touch makes the keyboard and mouse the device in use again.
	Pointer = cocos2d::EventListenerTouchOneByOne::create();
	Pointer->onTouchBegan = [this](cocos2d::Touch*, cocos2d::Event*)
	{
		LastDevice = model::InputDevice::Keyboard;
		return false;
	};
	_eventDispatcher->addEventListenerWithFixedPriority(Pointer, PointerPriority);
}

void ProfileWindow::onExit()
{
	_eventDispatcher->removeEventListener(Pointer);
	Pointer = nullptr;
	for (FVehicleHandle* const Preview : { &Tank, &OldTank })
	{
		if (*Preview)
		{
			(*Preview)->Destroy();
			*Preview = FVehicleHandle();
		}
	}
	Node::onExit();
}

PlayerProfile& ProfileWindow::GetProfile() const
{
	return GameContext::Get<ProfileManager>().GetForSeat(Seat);
}

widgets::Button* ProfileWindow::AddRow(const TFunction<void(), UiCallbackInlineSize>& InOnPress)
{
	LayoutWidget* const Column{ Panel->FindWidget("buttons") };
	const viewmodel::WidgetDef& Def{ Panel->GetDef() };
	const float Scale{ widgets::GetUiScale() };
	const float Width{ (Def.Rules.FixedSize.X - 2 * Def.Rules.Padding.X) * Scale };
	widgets::Button* const Row{ widgets::Button::create(std::string(), cocos2d::Size(Width, RowHeight * Scale), InOnPress) };
	Column->AppendNode(Row);
	List->AddButton(Row);
	return Row;
}

void ProfileWindow::Refresh()
{
	const PlayerProfile& Profile{ GetProfile() };
	if (ProfileRow)
	{
		ProfileRow->SetText(Format("COOP_PROFILE", Profile.Name));
		NewRow->SetEnabled(GameContext::Get<ProfileManager>().CanCreateSeatProfile(Seat));
	}
	NameRow->SetText(Format("PROFILE_NAME", Profile.Name));
	NameRow->SetSubtitle(std::string());
	ShowColor(*TurretRow, "PROFILE_TURRET", true, Profile.Colors);
	ShowColor(*HullRow, "PROFILE_HULL", false, Profile.Colors);
	List->LeaveDisabled();
}

void ProfileWindow::StepProfile(const int InDirection)
{
	if (GameContext::Get<ProfileManager>().StepSeatProfile(Seat, InDirection))
	{
		Refresh();
		ReplaceTank(InDirection);
	}
}

void ProfileWindow::CreateProfile()
{
	if (GameContext::Get<ProfileManager>().CreateSeatProfile(Seat))
	{
		Refresh();
		ReplaceTank(1);
	}
}

void ProfileWindow::StepColor(const bool bInTurret, const int InDirection)
{
	const PlayerProfile& Profile{ GetProfile() };
	model::TankSlotColors Colors{ Profile.Colors };
	LoadPresets(bInTurret).Step(bInTurret ? Colors.bTurret : Colors.bHull, bInTurret ? Colors.Turret : Colors.Hull, InDirection);
	GameContext::Get<ProfileManager>().SetColors(Profile.Id.View(), Colors);
	Refresh();
	ReplaceTank(InDirection, bInTurret ? TankPreviewPart::Turret : TankPreviewPart::Hull);
}

void ProfileWindow::ActivateName()
{
	if (LastDevice == model::InputDevice::Gamepad)
	{
		NameRow->SetSubtitle(GameContext::Get<StringsManager>().GetString("PROFILE_TYPE_HINT"));
		return;
	}
	NameRow->SetSubtitle(std::string());
	bTyping = true;
	List->SetLocked(true);
	Typing = widgets::TextInput::Create("PROFILE_NAME_FIELD", GetProfile().Name, GameContext::Get<UiStyle>().GetWidgets().SystemFont, NameFontSize * widgets::GetUiScale(), [](const std::string& InCurrent, const std::string& InInserted)
		{
			// Between two letters, so that a space counts as kept.
			const std::string Probe{ "a" + InInserted + "a" };
			return ProfileManager::CleanName(Probe) != Probe || CountCharacters(InCurrent) + CountCharacters(InInserted) > ProfileManager::MaxNameLength; }, [this](const bool bInKeep, const std::string& InText)
		{
			Typing = nullptr;
			// The field can end while the game is closing, after the profiles are gone.
			if (bInKeep && GameContext::Get().IsInitialized())
			{
				GameContext::Get<ProfileManager>().Rename(GetProfile().Id.View(), InText);
			} });
	if (!Typing)
	{
		return;
	}
	Typing->setPosition(convertToNodeSpace(NameRow->getParent()->convertToWorldSpace(NameRow->getPosition())));
	addChild(Typing, 1);
	NameRow->SetText(std::string());
}

void ProfileWindow::ReplaceTank(const int InDirection, const TankPreviewPart InPart)
{
	if (OldTank)
	{
		OldTank->Destroy();
		OldTank = FVehicleHandle();
	}
	if (OldStage)
	{
		OldStage->removeFromParent();
	}
	OldStage = Stage;
	OldTank = Tank;
	Stage = TankPreview::CreateStage();
	addChild(Stage, 1);
	Tank = TankPreview::CreateTank(*Stage, Seat > 0 ? GuestColorSlot : 0, "PROFILE_TANK");
	SlideDirection = InDirection;
	SlidePart = InPart;
	Slide = InDirection == 0 ? 1.0f : 0.0f;
	if (!Tank)
	{
		return;
	}
	const PlayerProfile& Profile{ GetProfile() };
	Tank->SetColors(Profile.Colors);
	TankStateScript::Apply(*Tank, TankStateScript::ForHealthShare(TankCondition::ForProfile(Profile.Id.View()).GetHealthShare()));
	if (Tank->GetVisual())
	{
		Tank->GetVisual()->RefreshTankLook();
	}
	UpdatePreview();
}

void ProfileWindow::UpdatePreview()
{
	cocos2d::Node* const Slot{ Panel->FindPart("tank") };
	if (!Slot || !Stage)
	{
		return;
	}
	const float Distance{ SlideDistance * widgets::GetUiScale() * static_cast<float>(SlideDirection) };
	// A swap of one part moves only that part: the other keeps its place at full strength, and the old tank shows only the part going out.
	const auto Place = [this, Slot](cocos2d::Node& InStage, const FVehicleHandle& InTank, const float InOffset, const float InOpacity, const bool bInIncoming)
	{
		TankPreview::Center(*this, *Slot, InStage, InTank);
		float HullOffset{ 0.0f };
		float HullOpacity{ InOpacity };
		float TurretOffset{ 0.0f };
		float TurretOpacity{ InOpacity };
		switch (SlidePart)
		{
		case TankPreviewPart::Turret:
			// the hull stays (the new one only); the turret slides on its own
			HullOpacity = bInIncoming ? 1.0f : 0.0f;
			TurretOffset = InOffset;
			break;
		case TankPreviewPart::Hull:
			// the hull slides with the turret held in place (the new one only)
			HullOffset = InOffset;
			TurretOffset = -InOffset;
			TurretOpacity = bInIncoming ? 1.0f : 0.0f;
			break;
		case TankPreviewPart::Whole:
			HullOffset = InOffset;
			break;
		}
		InStage.setPositionX(InStage.getPositionX() + HullOffset);
		if (InTank)
		{
			InTank->SetCulled(false);
			InTank->SetVisualVisible(true);
			TankPreview::PosePart(InTank, HullOpacity, TurretOpacity, TurretOffset, InStage.getScaleX());
			InTank->GetAttachments().Pulse("light");
		}
	};
	Place(*Stage, Tank, Distance * (1.0f - Slide), Slide, true);
	if (!OldStage)
	{
		return;
	}
	if (Slide < 1.0f)
	{
		Place(*OldStage, OldTank, -Distance * Slide, 1.0f - Slide, false);
		return;
	}
	if (OldTank)
	{
		OldTank->Destroy();
		OldTank = FVehicleHandle();
	}
	OldStage->removeFromParent();
	OldStage = nullptr;
}

void ProfileWindow::update(const float InDelta)
{
	InputManager& Input{ GameContext::Get<InputManager>() };
	// The player whose window this is left.
	if (Seat > 0 && (!Input.IsSlotTaken(Seat) || Input.IsSlotSuspended(Seat)))
	{
		Close();
		return;
	}
	if (bTyping && !Typing)
	{
		bTyping = false;
		List->SetLocked(false);
		Refresh();
	}
	Slide = std::min(1.0f, Slide + InDelta / SlideSeconds);
	UpdatePreview();
}

void ProfileWindow::Close()
{
	if (bClosed)
	{
		return;
	}
	bClosed = true;
	if (Typing)
	{
		Typing->Finish(true);
	}
	if (OnClose)
	{
		OnClose();
	}
}
} // namespace game::view::cocos
