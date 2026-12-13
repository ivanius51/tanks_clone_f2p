#include "ui/SquadHud.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/ObjectsFactory.h"
#include "game/objects/Vehicle.h"
#include "services/ConfigRefs.h"
#include "services/ProfileManager.h"
#include "view/cocos/CocosViewFactory.h"
#include "ui/CocosConvert.h"
#include "ui/ScreenFit.h"
#include "ui/Widgets.h"

namespace game::view::cocos
{

namespace
{
	constexpr int ModeBars{ 0 };
	constexpr int ModeChips{ 1 };
	constexpr int MaxSlots{ 3 };

	const cocos2d::Color4F PanelFill(0.07f, 0.08f, 0.11f, 0.85f);
	const cocos2d::Color4F TrackFill(0.10f, 0.11f, 0.15f, 0.95f);
	const cocos2d::Color4F HealthFill(0.30f, 0.80f, 0.30f, 1.0f);
	const cocos2d::Color4F AmmoFill(0.95f, 0.70f, 0.20f, 1.0f);

	float Share(const int InValue, const int InMax)
	{
		return InMax > 0 ? std::clamp(static_cast<float>(InValue) / static_cast<float>(InMax), 0.0f, 1.0f) : 0.0f;
	}

	float AmmoShare(const Vehicle& InAlly)
	{
		return InAlly.HasUnlimitedAmmo() ? 1.0f : Share(InAlly.GetAmmo(), InAlly.GetMaxAmmo());
	}

	std::string Tag(const int InSlot)
	{
		return "P" + std::to_string(InSlot + 2);
	}

	// The allies in view order: the tanks of the player's team that are not the player's own, at most Max.
	TArray<Vehicle*> CollectAllies(const int InMax)
	{
		TArray<Vehicle*> Allies;
		Vehicle* const Main = GameContext::GetPlayer();
		GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
			{
			if (&InTank == Main || InTank.GetTeam() != ETeam::Player || InTank.IsDestroying() || !InTank.IsInWorld() || static_cast<int>(Allies.Size()) >= InMax)
			{
				return;
			}
			Allies.PushBack(&InTank); });
		return Allies;
	}
}

SquadHud* SquadHud::create(cocos2d::Node* const InWorld)
{
	SquadHud* NewHud{ new (std::nothrow) SquadHud() };
	if (NewHud && NewHud->init(InWorld))
	{
		NewHud->autorelease();
		return NewHud;
	}
	CC_SAFE_DELETE(NewHud);
	return nullptr;
}

bool SquadHud::init(cocos2d::Node* const InWorld)
{
	if (!Node::init())
	{
		return false;
	}
	World = InWorld;
	LoadLook();
	Canvas = cocos2d::DrawNode::create();
	addChild(Canvas, 0);
	for (int Index = 0; Index < MaxSlots; ++Index)
	{
		for (TArray<Text>* const Group : { &Tags, &ArrowTexts })
		{
			Text Entry;
			Entry.Node = widgets::CreateLabel("", Settings.TagFontSize);
			Entry.Node->setVisible(false);
			addChild(Entry.Node, 1);
			Group->PushBack(std::move(Entry));
		}
	}
	scheduleUpdate();
	return true;
}

void SquadHud::LoadLook()
{
	const model::IConfigNode* const Node = config_refs::GetConfig(ids::configs::UiHud).FindChild("squad");
	if (!Node)
	{
		return;
	}
	Settings.Max = std::min(MaxSlots, Node->GetValueOr("max", Settings.Max));
	const char* const Keys[MaxSlots] = { "slot_1", "slot_2", "slot_3" };
	for (int Index = 0; Index < MaxSlots; ++Index)
	{
		model::Color Slot;
		if (Node->TryRead(Keys[Index], Slot))
		{
			Settings.SlotColors[Index] = cocos2d::Color4F(ToCocos(Slot));
		}
	}
	// A slot's colour is its tank's turret colour, so the display and the tank always agree; the HUD config colours are the fallback.
	if (const model::IConfigNode* const Slots = config_refs::GetConfig(ids::configs::TankLook).FindChild("slots"); Slots && Slots->GetItemCount() > 0)
	{
		for (int Index = 0; Index < MaxSlots; ++Index)
		{
			model::Color Turret;
			const model::IConfigNode* const Entry = Slots->GetItem(static_cast<std::size_t>(Index + 1) % Slots->GetItemCount());
			if (Entry && Entry->TryRead("turret", Turret))
			{
				Settings.SlotColors[Index] = cocos2d::Color4F(ToCocos(Turret));
			}
		}
	}
	Settings.BarWidth = Node->GetValueOr("bar_width", Settings.BarWidth);
	Settings.BarHealthHeight = Node->GetValueOr("bar_health_height", Settings.BarHealthHeight);
	Settings.BarAmmoHeight = Node->GetValueOr("bar_ammo_height", Settings.BarAmmoHeight);
	Settings.UnderOffsetTiles = Node->GetValueOr("under_offset_tiles", Settings.UnderOffsetTiles);
	Settings.TagFontSize = Node->GetValueOr("tag_font_size", Settings.TagFontSize);
	Settings.ChipWidth = Node->GetValueOr("chip_width", Settings.ChipWidth);
	Settings.ChipHeight = Node->GetValueOr("chip_height", Settings.ChipHeight);
	Settings.ChipGap = Node->GetValueOr("chip_gap", Settings.ChipGap);
	Settings.ChipX = Node->GetValueOr("chip_x", Settings.ChipX);
	Settings.ChipTop = Node->GetValueOr("chip_top", Settings.ChipTop);
	Settings.ChipFontSize = Node->GetValueOr("chip_font_size", Settings.ChipFontSize);
	Settings.ArrowSize = Node->GetValueOr("arrow_size", Settings.ArrowSize);
	Settings.ArrowMargin = Node->GetValueOr("arrow_margin", Settings.ArrowMargin);
	Settings.ArrowFontSize = Node->GetValueOr("arrow_font_size", Settings.ArrowFontSize);
}

cocos2d::Color4F SquadHud::AllyColor(const Vehicle& InAlly, const int InSlot) const
{
	// The tank's own colour, else the slot's, so the display and the tank always agree.
	const model::TankSlotColors& Own{ InAlly.GetColors() };
	return Own.bTurret ? cocos2d::Color4F(ToCocos(Own.Turret)) : Settings.SlotColors[std::clamp(InSlot, 0, MaxSlots - 1)];
}

cocos2d::Color3B SquadHud::AllyColor3B(const Vehicle& InAlly, const int InSlot) const
{
	const cocos2d::Color4F Color{ AllyColor(InAlly, InSlot) };
	return cocos2d::Color3B(static_cast<GLubyte>(Color.r * 255.0f), static_cast<GLubyte>(Color.g * 255.0f), static_cast<GLubyte>(Color.b * 255.0f));
}

void SquadHud::ShowText(Text& InOutText, const std::string& InValue, const cocos2d::Vec2& InPosition, const cocos2d::Color3B& InColor, const cocos2d::Vec2& InAnchor)
{
	if (InOutText.Shown != InValue)
	{
		InOutText.Node->setString(InValue);
		InOutText.Shown = InValue;
	}
	InOutText.Node->setColor(InColor);
	InOutText.Node->setAnchorPoint(InAnchor);
	InOutText.Node->setPosition(InPosition);
	InOutText.Node->setVisible(true);
}

cocos2d::Vec2 SquadHud::ScreenPosition(const Vehicle& InTank) const
{
	// Where the tank is drawn (the 3D look tilts and lifts it), in this node's space: the one the visible rectangle and the drawing use.
	if (cocos2d::Node* const Drawn = GameContext::Get<CocosViewFactory>().FindNode(InTank); Drawn && Drawn->getParent())
	{
		return convertToNodeSpace(Drawn->getParent()->convertToWorldSpace(Drawn->getPosition()));
	}
	return convertToNodeSpace(World->convertToWorldSpace(ToCocos(InTank.GetPosition())));
}

void SquadHud::update(const float)
{
	Canvas->clear();
	for (Text& Entry : Tags)
	{
		Entry.Node->setVisible(false);
	}
	for (Text& Entry : ArrowTexts)
	{
		Entry.Node->setVisible(false);
	}
	const TArray<Vehicle*> Allies{ CollectAllies(Settings.Max) };
	if (Allies.IsEmpty() || !World)
	{
		return;
	}
	const int Mode{ GameContext::Get<ProfileManager>().GetSettings().SquadHudMode };
	const cocos2d::Rect Visible{ ToCocos(GetScreenLayout().GetVisibleRect()) };
	for (int Slot = 0; Slot < static_cast<int>(Allies.Size()); ++Slot)
	{
		const Vehicle& Ally{ *Allies[Slot] };
		const cocos2d::Vec2 Screen{ ScreenPosition(Ally) };
		if (!Visible.containsPoint(Screen))
		{
			DrawArrow(Ally, Slot, Screen, Visible);
		}
		else if (Mode == ModeBars)
		{
			DrawBars(Ally, Slot, Screen);
		}
		if (Mode == ModeChips)
		{
			DrawChip(Ally, Slot, Visible);
		}
	}
}

void SquadHud::DrawBars(const Vehicle& InAlly, const int InSlot, const cocos2d::Vec2& InScreen)
{
	const float Offset{ -Settings.UnderOffsetTiles * (World->convertToWorldSpace(cocos2d::Vec2(0.0f, TileSize)).y - World->convertToWorldSpace(cocos2d::Vec2::ZERO).y) };
	const float Half{ Settings.BarWidth / 2.0f };
	// Near the bottom edge the bars go above the tank, so they never drop into the bottom panel.
	float Top{ InScreen.y + Offset };
	if (Top - Settings.BarHealthHeight - Settings.BarAmmoHeight - 20.0f < ToCocos(GetScreenLayout().GetVisibleRect()).getMinY() + BottomHudHeight)
	{
		Top = InScreen.y - Offset + Settings.BarHealthHeight + Settings.BarAmmoHeight;
	}
	const cocos2d::Vec2 HealthLow(InScreen.x - Half, Top - Settings.BarHealthHeight);
	const cocos2d::Vec2 AmmoLow(InScreen.x - Half, HealthLow.y - 2.0f - Settings.BarAmmoHeight);
	Canvas->drawSolidRect(HealthLow - cocos2d::Vec2(2.0f, 1.0f), HealthLow + cocos2d::Vec2(Settings.BarWidth + 2.0f, Settings.BarHealthHeight + 1.0f), PanelFill);
	Canvas->drawSolidRect(HealthLow, HealthLow + cocos2d::Vec2(Settings.BarWidth * Share(InAlly.GetHealth(), InAlly.GetMaxHealth()), Settings.BarHealthHeight), HealthFill);
	Canvas->drawSolidRect(AmmoLow, AmmoLow + cocos2d::Vec2(Settings.BarWidth, Settings.BarAmmoHeight), TrackFill);
	Canvas->drawSolidRect(AmmoLow, AmmoLow + cocos2d::Vec2(Settings.BarWidth * AmmoShare(InAlly), Settings.BarAmmoHeight), AmmoFill);
	Canvas->drawSolidRect(HealthLow - cocos2d::Vec2(10.0f, 0.0f), HealthLow + cocos2d::Vec2(-4.0f, Settings.BarHealthHeight + 2.0f + Settings.BarAmmoHeight), AllyColor(InAlly, InSlot));
	ShowText(Tags[InSlot], Tag(InSlot), cocos2d::Vec2(InScreen.x, AmmoLow.y - 2.0f), AllyColor3B(InAlly, InSlot), cocos2d::Vec2(0.5f, 1.0f));
}

void SquadHud::DrawChip(const Vehicle& InAlly, const int InSlot, const cocos2d::Rect& InVisible)
{
	const float Left{ InVisible.getMinX() + Settings.ChipX };
	const float Top{ InVisible.getMaxY() - Settings.ChipTop - static_cast<float>(InSlot) * (Settings.ChipHeight + Settings.ChipGap) };
	const cocos2d::Vec2 Low(Left, Top - Settings.ChipHeight);
	const cocos2d::Vec2 High(Left + Settings.ChipWidth, Top);
	Canvas->drawSolidRect(Low, High, PanelFill);
	Canvas->drawRect(Low, High, AllyColor(InAlly, InSlot));
	Canvas->drawSolidRect(Low, cocos2d::Vec2(Low.x + 5.0f, High.y), AllyColor(InAlly, InSlot));
	const float BarLeft{ Low.x + 44.0f };
	const float BarWidth{ Settings.ChipWidth - 52.0f };
	Canvas->drawSolidRect(cocos2d::Vec2(BarLeft, High.y - 22.0f), cocos2d::Vec2(BarLeft + BarWidth, High.y - 14.0f), TrackFill);
	Canvas->drawSolidRect(cocos2d::Vec2(BarLeft, High.y - 22.0f), cocos2d::Vec2(BarLeft + BarWidth * Share(InAlly.GetHealth(), InAlly.GetMaxHealth()), High.y - 14.0f), HealthFill);
	Canvas->drawSolidRect(cocos2d::Vec2(BarLeft, High.y - 30.0f), cocos2d::Vec2(BarLeft + BarWidth, High.y - 26.0f), TrackFill);
	Canvas->drawSolidRect(cocos2d::Vec2(BarLeft, High.y - 30.0f), cocos2d::Vec2(BarLeft + BarWidth * AmmoShare(InAlly), High.y - 26.0f), AmmoFill);
	ShowText(Tags[InSlot], Tag(InSlot), cocos2d::Vec2(Low.x + 12.0f, High.y - 4.0f), AllyColor3B(InAlly, InSlot), cocos2d::Vec2(0.0f, 1.0f));
}

void SquadHud::DrawArrow(const Vehicle& InAlly, const int InSlot, const cocos2d::Vec2& InScreen, const cocos2d::Rect& InVisible)
{
	const cocos2d::Vec2 Centre(InVisible.getMidX(), InVisible.getMidY());
	cocos2d::Vec2 Direction{ InScreen - Centre };
	if (Direction.getLengthSq() < 1.0f)
	{
		return;
	}
	Direction.normalize();
	const float Margin{ Settings.ArrowMargin };
	const cocos2d::Vec2 Point(std::clamp(InScreen.x, InVisible.getMinX() + Margin, InVisible.getMaxX() - Margin),
		std::clamp(InScreen.y, InVisible.getMinY() + Margin, InVisible.getMaxY() - Margin));
	const cocos2d::Vec2 Side(-Direction.y, Direction.x);
	const float Size{ Settings.ArrowSize };
	Canvas->drawTriangle(Point + Direction * Size, Point - Direction * (Size * 0.4f) + Side * (Size * 0.8f), Point - Direction * (Size * 0.4f) - Side * (Size * 0.8f), AllyColor(InAlly, InSlot));
	const Vehicle* const Main = GameContext::GetPlayer();
	std::string Caption{ Tag(InSlot) };
	if (Main)
	{
		Caption += "  " + std::to_string(static_cast<int>(InAlly.GetPosition().DistanceTo(Main->GetPosition()) / TileSize));
	}
	ShowText(ArrowTexts[InSlot], Caption, Point - Direction * (Size * 2.2f), AllyColor3B(InAlly, InSlot), cocos2d::Vec2(0.5f, 0.5f));
}

} // namespace game::view::cocos
