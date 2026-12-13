#include "scenes/battle/AiDebugOverlay.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/ai/PlayerBot.h"
#include "game/ai/TankAi.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "scenes/battle/BattleCommon.h"
#include "ui/CocosConvert.h"
#include "ui/Widgets.h"

namespace game::view::cocos
{
namespace
{
	constexpr float AiDebugFontSize{ 11.0f };
	constexpr float AiBotPanelY{ 0.45f };
	constexpr int ZAiDebug{ 100 };
	constexpr unsigned CircleSegments{ 32 };
}

void AiDebugOverlay::Attach(cocos2d::Node& InHost, cocos2d::Node& InWorld)
{
	AiDebugLayer = cocos2d::Node::create();
	InWorld.addChild(AiDebugLayer, ZAiDebug);
	AiDebugDraw = cocos2d::DrawNode::create();
	AiDebugLayer->addChild(AiDebugDraw);
	AiDebugPanel = widgets::CreateLabel("", AiDebugFontSize, widgets::colors::Accent(), false);
	AiDebugPanel->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
	const cocos2d::Vec2 Origin{ cocos2d::Director::getInstance()->getVisibleOrigin() };
	const cocos2d::Size Visible{ cocos2d::Director::getInstance()->getVisibleSize() };
	AiDebugPanel->setPosition(Origin + cocos2d::Vec2(Visible.width * DebugPanelX, Visible.height * DebugPanelY));
	AiDebugPanel->setVisible(false);
	InHost.addChild(AiDebugPanel, ZHud + 1);
	AiBotPanel = widgets::CreateLabel("", AiDebugFontSize, widgets::colors::Accent(), false);
	AiBotPanel->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
	AiBotPanel->setPosition(Origin + cocos2d::Vec2(Visible.width * DebugPanelX, Visible.height * AiBotPanelY));
	AiBotPanel->setVisible(false);
	InHost.addChild(AiBotPanel, ZHud + 1);
	AiPanelBackground = cocos2d::DrawNode::create();
	InHost.addChild(AiPanelBackground, ZHud);
}

void AiDebugOverlay::Update(PlayerBot* const InBot, const Vehicle* const InPlayer)
{
	if (!AiDebugLayer)
	{
		return;
	}
	size_t Used{ 0 };
	std::string Panel;
	if (bShown)
	{
		GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([this, &Used, &Panel](Vehicle& InTank)
			{
					if (InTank.IsDestroying() || !InTank.GetAi() || !InTank.GetVisual())
					{
						return;
					}
					if (Used == AiDebugLabels.Size())
					{
						cocos2d::Label* const NewLabel = widgets::CreateLabel("", AiDebugFontSize, widgets::colors::Accent(), false);
						AiDebugLayer->addChild(NewLabel);
						AiDebugLabels.PushBack(NewLabel);
					}
					cocos2d::Label* const CurrentLabel = AiDebugLabels[Used++];
					const std::string Tag{ "#" + std::to_string(Used) + " " + std::string(model::GetTacticName(InTank.GetAi()->GetTactic()))
						+ "\nhp " + std::to_string(InTank.GetHealth()) + "/" + std::to_string(InTank.GetMaxHealth()) };
					CurrentLabel->setString(Tag);
					Panel += Tag + "  " + std::string(InTank.GetName().View()) + "  hp " + std::to_string(InTank.GetHealth()) + "/" + std::to_string(InTank.GetMaxHealth())
						+ "  arm " + std::to_string(InTank.GetArmor()) + "  dmg " + std::to_string(InTank.GetDamage())
						+ "  spd " + std::to_string(static_cast<int>(InTank.GetSpeed())) + "  phase " + std::to_string(InTank.GetPhase())
						+ (InTank.GetReloadRemaining() > 0.0f ? "  reload" : "");
					for (const BuffSet::Active& CurrentBuff : InTank.GetBuffs().GetActive())
					{
						Panel += "  +" + std::string(CurrentBuff.Def.Id.View());
					}
					for (size_t Index = 0; Index < InTank.GetAbilityCount(); ++Index)
					{
						const Ability* const CurrentAbility = InTank.GetAbility(Index);
						if (CurrentAbility && CurrentAbility->GetCooldownRemaining() > 0.0f)
						{
							Panel += "  cd" + std::to_string(Index) + " " + std::to_string(static_cast<int>(std::ceil(CurrentAbility->GetCooldownRemaining()))) + "s";
						}
					}
					Panel += "\n";
					CurrentLabel->setPosition(view::cocos::ToCocos(InTank.GetPosition()) + cocos2d::Vec2(0.0f, TileSize * 0.75f));
					CurrentLabel->setVisible(true); });
	}
	for (size_t Index = Used; Index < AiDebugLabels.Size(); ++Index)
	{
		AiDebugLabels[Index]->setVisible(false);
	}
	std::string BotText;
	DrawBotDebug(InBot, InPlayer, BotText);
	AiDebugPanel->setString(Panel);
	AiDebugPanel->setVisible(bShown);
	AiBotPanel->setString(BotText);
	AiBotPanel->setVisible(bShown && !BotText.empty());
	AiPanelBackground->clear();
	if (bShown)
	{
		for (const cocos2d::Label* const Box : { AiDebugPanel, AiBotPanel })
		{
			if (Box->isVisible())
			{
				const cocos2d::Vec2 Corner{ Box->getPosition() };
				const cocos2d::Size Size{ Box->getContentSize() };
				AiPanelBackground->drawSolidRect(cocos2d::Vec2(Corner.x - 4.0f, Corner.y - Size.height - 4.0f), cocos2d::Vec2(Corner.x + Size.width + 4.0f, Corner.y + 4.0f), cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.6f));
			}
		}
	}
}

void AiDebugOverlay::DrawBotDebug(PlayerBot* const InBot, const Vehicle* const InPlayer, std::string& InOutPanel)
{
	AiDebugDraw->clear();
	if (bShown)
	{
		DrawPhysics(InPlayer);
	}
	if (InBot)
	{
		InBot->SetDebug(bShown);
	}
	if (!bShown || !InBot || !InPlayer || !InPlayer->GetVisual())
	{
		return;
	}
	const PlayerBot::DebugInfo& Info{ InBot->GetDebug() };
	const auto CellCorner = [](const model::GridCell& InCell)
	{
		return cocos2d::Vec2(InCell.X * TileSize, InCell.Y * TileSize);
	};
	// What the path finder thinks is a wall: red = stone, orange = breakable.
	for (const auto& Entry : Info.Cells)
	{
		const cocos2d::Vec2 Corner{ CellCorner(Entry.first) };
		const cocos2d::Color4F Fill{ Entry.second == model::CellPass::Blocked ? cocos2d::Color4F(1.0f, 0.1f, 0.1f, 0.25f) : cocos2d::Color4F(1.0f, 0.6f, 0.1f, 0.2f) };
		AiDebugDraw->drawSolidRect(Corner, Corner + cocos2d::Vec2(TileSize, TileSize), Fill);
	}
	// The path the bot follows to its target.
	cocos2d::Vec2 Previous{ view::cocos::ToCocos(InPlayer->GetPosition()) };
	for (const model::GridCell& Step : Info.Path)
	{
		const cocos2d::Vec2 Centre{ CellCorner(Step) + cocos2d::Vec2(TileSize * 0.5f, TileSize * 0.5f) };
		AiDebugDraw->drawLine(Previous, Centre, cocos2d::Color4F(1.0f, 0.9f, 0.1f, 1.0f));
		AiDebugDraw->drawDot(Centre, 4.0f, cocos2d::Color4F(1.0f, 0.9f, 0.1f, 1.0f));
		Previous = Centre;
	}
	if (!Info.Path.IsEmpty())
	{
		AiDebugDraw->drawDot(cocos2d::Vec2(Info.Target.X, Info.Target.Y), 6.0f, cocos2d::Color4F(0.2f, 1.0f, 0.2f, 1.0f));
	}
	InOutPanel += "\nAUTO AI: " + Info.Summary + "\n";
	for (const std::string& Line : Info.Log)
	{
		InOutPanel += Line + "\n";
	}
}

void AiDebugOverlay::DrawPhysics(const Vehicle* const InPlayer)
{
	const cocos2d::Color4F CellColor(0.2f, 0.9f, 1.0f, 0.8f);
	const cocos2d::Color4F TankColor(1.0f, 0.2f, 1.0f, 0.9f);
	const cocos2d::Color4F BulletColor(1.0f, 1.0f, 1.0f, 0.9f);
	const cocos2d::Color4F BoundsColor(0.2f, 1.0f, 0.2f, 0.8f);
	ObjectsFactory& Factory{ GameContext::Get<ObjectsFactory>() };
	// Walls without a picture are included: the blockers under decor are such walls.
	Factory.ForEachObject<Wall>([this, &CellColor](Wall& InWall)
		{
		if (InWall.IsDestroying() || !InWall.IsInWorld())
		{
			return;
		}
		const model::CellGrid& Mask{ InWall.GetMask() };
		const model::RectF Box{ InWall.GetCollisionRect() };
		const float Cell{ InWall.GetCellSize() };
		for (int Row = 0; Row < Mask.GetCellsPerSide(); ++Row)
		{
			for (int Column = 0; Column < Mask.GetCellsPerSide(); ++Column)
			{
				if (Mask.IsSolid(Column, Row))
				{
					const cocos2d::Vec2 Low(Box.Origin.X + Column * Cell, Box.Origin.Y + Row * Cell);
					AiDebugDraw->drawRect(Low, Low + cocos2d::Vec2(Cell, Cell), CellColor);
				}
			}
		} });
	// Tanks collide as the circle inside their box (MovableObject::CanMoveTo).
	Factory.ForEachObject<Vehicle>([this, &TankColor](Vehicle& InTank)
		{
		if (InTank.IsDestroying() || !InTank.IsInWorld())
		{
			return;
		}
		const model::RectF Box{ InTank.GetCollisionRect() };
		AiDebugDraw->drawCircle(view::cocos::ToCocos(Box.GetCenter()), std::min(Box.Size.X, Box.Size.Y) * 0.5f, 0.0f, CircleSegments, false, TankColor); });
	Factory.ForEachObject<Bullet>([this, &BulletColor](Bullet& InBullet)
		{
		if (InBullet.IsDestroying() || !InBullet.IsInWorld())
		{
			return;
		}
		const model::RectF Box{ InBullet.GetCollisionRect() };
		const cocos2d::Vec2 Low(Box.Origin.X, Box.Origin.Y);
		AiDebugDraw->drawRect(Low, Low + cocos2d::Vec2(Box.Size.X, Box.Size.Y), BulletColor); });
	if (InPlayer && InPlayer->HasBounds())
	{
		const model::RectF& Bounds{ InPlayer->GetBounds() };
		const cocos2d::Vec2 Low(Bounds.Origin.X, Bounds.Origin.Y);
		AiDebugDraw->drawRect(Low, Low + cocos2d::Vec2(Bounds.Size.X, Bounds.Size.Y), BoundsColor);
	}
}
} // namespace game::view::cocos
