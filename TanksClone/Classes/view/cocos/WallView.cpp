#include "view/cocos/WallView.h"

#include <algorithm>
#include <iterator>

#include "model/base/Random.h"
#include "core/ObjectCast.h"
#include "ui/RenderOrder.h"

namespace game::view::cocos
{
namespace
{
	constexpr int CellSpriteTag = 7001;
	constexpr int BleedTag = 7002;
	const cocos2d::Color3B DamagedCellColor(170, 160, 150);
}

void WallView::Bind(cocos2d::Node* const InNode)
{
	Bound = InNode;
}

void WallView::Draw(const model::CellGrid& InMask, const bool bInMerged, const TArray<model::CellCoord>& InBroken, const model::Vec2f& InHeading)
{
	Heading = cocos2d::Vec2(InHeading.X, InHeading.Y);
	auto CurrentSprite = CheckedCast<cocos2d::Sprite>(Bound);
	if (!CurrentSprite || !CurrentSprite->getTexture())
	{
		return;
	}

	const cocos2d::Rect CurrentFrame = CurrentSprite->getTextureRect();
	const int CurrentSize = InMask.GetCellsPerSide();
	const float CellWidth = CurrentFrame.size.width / CurrentSize;
	const float CellHeight = CurrentFrame.size.height / CurrentSize;

	CurrentSprite->setCascadeOpacityEnabled(false);
	CurrentSprite->setOpacity(0);
	for (const int Tag : { CellSpriteTag, BleedTag })
	{
		while (cocos2d::Node* Old = CurrentSprite->getChildByTag(Tag))
		{
			Old->removeFromParent();
		}
	}
	bool bIntact = !bInMerged && InBroken.IsEmpty();
	for (int Row = 0; Row < CurrentSize && bIntact; ++Row)
	{
		for (int Column = 0; Column < CurrentSize && bIntact; ++Column)
		{
			bIntact = InMask.GetCellHealth(Column, Row) >= InMask.GetFullCellHealth();
		}
	}
	// An untouched block is drawn whole: no seams to hide and one sprite instead of one per cell.
	if (bIntact)
	{
		CurrentSprite->setOpacity(255);
		if (Look.EdgeBleedOpacity > 0.0f)
		{
			auto Bleed = cocos2d::Sprite::createWithTexture(CurrentSprite->getTexture(), CurrentFrame);
			Bleed->setPosition(CurrentFrame.size.width * 0.5f, CurrentFrame.size.height * 0.5f);
			Bleed->setScale((CurrentFrame.size.width + 2.0f) / CurrentFrame.size.width, (CurrentFrame.size.height + 2.0f) / CurrentFrame.size.height);
			Bleed->setOpacity(static_cast<uint8_t>(Look.EdgeBleedOpacity * 255.0f));
			CurrentSprite->addChild(Bleed, -1, BleedTag);
		}
		return;
	}
	for (int Row = 0; Row < CurrentSize; ++Row)
	{
		for (int Column = 0; Column < CurrentSize; ++Column)
		{
			const int CurrentHealth = InMask.GetCellHealth(Column, Row);
			const bool bJustBroke = std::any_of(InBroken.begin(), InBroken.end(), [Column, Row](const model::CellCoord& InCell)
				{ return InCell.Column == Column && InCell.Row == Row; });
			if (CurrentHealth <= 0 && !bJustBroke)
			{
				continue;
			}
			if (bInMerged && !bJustBroke)
			{
				continue;
			}
			const cocos2d::Rect Part(CurrentFrame.origin.x + Column * CellWidth, CurrentFrame.origin.y + (CurrentSize - 1 - Row) * CellHeight, CellWidth, CellHeight);
			auto CellSprite = cocos2d::Sprite::createWithTexture(CurrentSprite->getTexture(), Part);
			CellSprite->setPosition((Column + 0.5f) * CellWidth, (Row + 0.5f) * CellHeight);
			// A pixel of overlap hides the seams the camera's fractional positions open between cell sprites.
			CellSprite->setScale((CellWidth + 1.0f) / CellWidth, (CellHeight + 1.0f) / CellHeight);
			if (Look.EdgeBleedOpacity > 0.0f && !bJustBroke)
			{
				// A see-through copy one texel larger each way pokes past the block, so neighbouring blocks overlap softly.
				auto Bleed = cocos2d::Sprite::createWithTexture(CurrentSprite->getTexture(), Part);
				Bleed->setPosition(CellSprite->getPosition());
				Bleed->setScale((CellWidth + 2.0f) / CellWidth, (CellHeight + 2.0f) / CellHeight);
				Bleed->setOpacity(static_cast<uint8_t>(Look.EdgeBleedOpacity * 255.0f));
				if (CurrentHealth < InMask.GetFullCellHealth())
				{
					Bleed->setColor(DamagedCellColor);
				}
				CurrentSprite->addChild(Bleed, -1, CellSpriteTag);
			}
			if (bJustBroke)
			{
				CurrentSprite->addChild(CellSprite);
				ThrowDebris(*CellSprite);
				continue;
			}
			if (CurrentHealth < InMask.GetFullCellHealth())
			{
				CellSprite->setColor(DamagedCellColor);
			}
			CurrentSprite->addChild(CellSprite, 0, CellSpriteTag);
		}
	}
}

void WallView::ThrowDebris(cocos2d::Sprite& InCell)
{
	cocos2d::Node* const Owner = InCell.getParent();
	cocos2d::Node* const Layer = Owner ? Owner->getParent() : nullptr;
	if (!Layer)
	{
		InCell.removeFromParent();
		return;
	}
	// Moved to the layer so the piece outlives the wall node.
	const cocos2d::Vec2 Position = Layer->convertToNodeSpace(Owner->convertToWorldSpace(InCell.getPosition()));
	const cocos2d::Vec2 Center = Owner->getPosition();
	InCell.retain();
	InCell.removeFromParent();
	InCell.setPosition(Position);
	Layer->addChild(&InCell, view::cocos::GetZOrder(model::RenderLayer::Debris));
	InCell.release();

	cocos2d::Vec2 Around = Position - Center;
	Around = Around.isZero() ? cocos2d::Vec2(0.0f, 1.0f) : Around.getNormalized();
	cocos2d::Vec2 Outward = Heading.isZero() ? Around : Heading * Look.DebrisForwardShare + Around * (1.0f - Look.DebrisForwardShare);
	Outward = Outward.isZero() ? Around : Outward.getNormalized();
	Outward.rotate(cocos2d::Vec2::ZERO, model::VisualRandom().Float(-0.6f, 0.6f));
	const float Distance = Look.DebrisDistance * model::VisualRandom().Float(0.6f, 1.0f);
	if (model::VisualRandom().Float(0.0f, 1.0f) < Look.BigPieceChance)
	{
		ThrowBigPiece(InCell, Position, Outward);
	}
	InCell.setColor(DamagedCellColor);
	InCell.runAction(cocos2d::Sequence::create(
		cocos2d::Spawn::create(
			cocos2d::EaseOut::create(cocos2d::MoveBy::create(Look.DebrisSeconds, Outward * Distance), 2.0f),
			cocos2d::RotateBy::create(Look.DebrisSeconds, model::VisualRandom().Float(-180.0f, 180.0f)),
			cocos2d::ScaleTo::create(Look.DebrisSeconds, 0.3f),
			nullptr),
		cocos2d::DelayTime::create(Look.DebrisLingerSeconds),
		cocos2d::FadeOut::create(Look.DebrisSeconds * 0.4f),
		cocos2d::RemoveSelf::create(),
		nullptr));
}

void WallView::ThrowBigPiece(cocos2d::Sprite& InCell, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InHeading)
{
	struct PieceShape
	{
		float Columns;
		float Rows;
	};
	static constexpr PieceShape Shapes[] = { { 2.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 2.0f }, { 2.0f, 2.0f } };
	const PieceShape Shape = Shapes[model::VisualRandom().Int(0, static_cast<int>(std::size(Shapes)) - 1)];
	const cocos2d::Rect Cell = InCell.getTextureRect();
	const cocos2d::Rect Part(Cell.origin.x, Cell.origin.y, Cell.size.width * Shape.Columns, Cell.size.height * Shape.Rows);
	cocos2d::Sprite* const Piece = cocos2d::Sprite::createWithTexture(InCell.getTexture(), Part);
	cocos2d::Node* const Layer = InCell.getParent();
	if (!Piece || !Layer)
	{
		return;
	}
	Piece->setPosition(InPosition);
	Piece->setScale(InCell.getScaleX());
	Piece->setColor(DamagedCellColor);
	Layer->addChild(Piece, view::cocos::GetZOrder(model::RenderLayer::Debris));
	const float Distance = Look.DebrisDistance * model::VisualRandom().Float(0.8f, 1.6f);
	const float Turn = model::VisualRandom().Float(-120.0f, 120.0f);
	Piece->runAction(cocos2d::Sequence::create(
		cocos2d::Spawn::create(cocos2d::EaseOut::create(cocos2d::MoveBy::create(Look.DebrisSeconds, InHeading * Distance), 2.0f),
			cocos2d::RotateBy::create(Look.DebrisSeconds, Turn), nullptr),
		cocos2d::DelayTime::create(Look.BigPieceStaySeconds),
		cocos2d::FadeOut::create(Look.DebrisSeconds),
		cocos2d::RemoveSelf::create(),
		nullptr));
}

void WallView::ThrowAllDebris()
{
	// A block destroyed while still whole has no cells to throw: it just goes.
	if (Bound)
	{
		Bound->removeChildByTag(BleedTag);
	}
	while (Bound)
	{
		auto* const Cell = static_cast<cocos2d::Sprite*>(Bound->getChildByTag(CellSpriteTag));
		if (!Cell)
		{
			break;
		}
		Cell->setTag(cocos2d::Node::INVALID_TAG);
		ThrowDebris(*Cell);
	}
}

} // namespace game::view::cocos
