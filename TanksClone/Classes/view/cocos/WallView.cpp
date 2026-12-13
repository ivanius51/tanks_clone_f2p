#include "view/cocos/WallView.h"
#include "view/cocos/fx/GroundShadow.h"
#include "view/cocos/fx/Effects.h"

#include "view/cocos/ConfigColor.h"
#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "services/ArtStyle.h"
#include "services/DepthLook.h"
#include "core/GameContext.h"

#include <algorithm>
#include <iterator>

#include "model/base/Random.h"
#include "core/ObjectCast.h"
#include "ui/RenderOrder.h"
#include "model/base/MathTypes.h"
#include "model/physics/CellGrid.h"
#include "model/render/ShadowShape.h"

namespace game::view::cocos
{
WallLook ReadWallLook(const model::JsonValue::Object& InData)
{
	WallLook Look;
	Look.DebrisSeconds = DataConverter::GetFloat(InData, "debris_seconds", Look.DebrisSeconds);
	Look.bSideFace = DataConverter::GetBool(InData, "side_face", false) && GetActiveArtStyle().WallView != model::EWallViewMode::TopDown;
	Look.EdgeBleedOpacity = DataConverter::GetFloat(InData, "edge_bleed_opacity", Look.EdgeBleedOpacity);
	Look.DebrisDistance = DataConverter::GetFloat(InData, "debris_distance_tiles", 0.4f) * TileSize;
	Look.DebrisLingerSeconds = DataConverter::GetFloat(InData, "debris_linger_seconds", 0.35f);
	Look.DebrisForwardShare = DataConverter::GetFloat(InData, "debris_forward_share", 0.7f);
	Look.BigPieceChance = DataConverter::GetFloat(InData, "big_piece_chance", 0.2f);
	Look.BigPieceStaySeconds = DataConverter::GetFloat(InData, "big_piece_stay_seconds", 4.0f);
	Look.BreakPieces = static_cast<int>(DataConverter::GetFloat(InData, "break_pieces", 0.0f));
	Look.BreakPiecesBrightness = DataConverter::GetFloat(InData, "break_pieces_brightness", Look.BreakPiecesBrightness);
	if (const model::JsonValue* const Heat = InData.Find("heat_color"))
	{
		Look.HeatColor = ToColor3B(*Heat);
	}
	Look.RoofTexture = DataConverter::GetString(InData, "roof_texture", "");
	Look.InteriorTexture = DataConverter::GetString(InData, "interior_texture", "");
	Look.BuildingHeight = DataConverter::GetFloat(InData, "building_height", Look.BuildingHeight);
	if (GetActiveArtStyle().WallView != model::EWallViewMode::TopDown)
	{
		Look.FrontTexture = DataConverter::GetString(InData, "front_texture", "");
	}
	return Look;
}

namespace
{
	constexpr int CellSpriteTag{ 7001 };
	constexpr int BleedTag{ 7002 };
	// The share of a building's width and height that counts as its corner, and how much of the roof there stays as rubble.
	constexpr float RubbleCornerShare{ 0.22f };
	constexpr float RubbleKeepChance{ 0.6f };
	constexpr int SideTag{ 7003 };
	constexpr int InteriorTag{ 7004 };
	constexpr int RoofTag{ 7005 };
	constexpr int FrontTag{ 7006 };
	constexpr int RoofCells{ 16 };
	// The front face takes this share of the building height (same as a wall's side face).
	constexpr float FrontShare{ 0.25f };
	// The roof is intact down to this share of health, then tears open until about this share of it is gone.
	constexpr float RoofIntactShare{ 0.9f };
	constexpr float RoofMaxHoles{ 0.75f };
	constexpr int SideZ{ 1 };
	// The same height whatever size the break cells are.
	constexpr float SideShare{ 0.25f };
	const cocos2d::Color3B DamagedCellColor(170, 160, 150);
	const cocos2d::Color3B SideColor(130, 122, 118);
}

void WallView::Bind(cocos2d::Node* const InNode)
{
	Bound = InNode;
}

void WallView::Draw(const model::CellGrid& InMask, const bool bInMerged, const TArray<model::CellCoord>& InBroken, const model::Vec2f& InHeading, const std::uint32_t InOpenBelow)
{
	Heading = cocos2d::Vec2(InHeading.X, InHeading.Y);
	auto CurrentSprite{ CheckedCast<cocos2d::Sprite>(Bound) };
	if (!CurrentSprite || !CurrentSprite->getTexture())
	{
		return;
	}

	const cocos2d::Rect CurrentFrame{ CurrentSprite->getTextureRect() };
	const int CurrentSize{ InMask.GetCellsPerSide() };
	const float CellWidth{ CurrentFrame.size.width / CurrentSize };
	const float CellHeight{ CurrentFrame.size.height / CurrentSize };

	CurrentSprite->setCascadeOpacityEnabled(false);
	CurrentSprite->setOpacity(0);
	for (const int Tag : { CellSpriteTag, BleedTag, SideTag })
	{
		while (cocos2d::Node* Old = CurrentSprite->getChildByTag(Tag))
		{
			Old->removeFromParent();
		}
	}
	bool bIntact{ !bInMerged && InBroken.IsEmpty() };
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
			auto Bleed{ cocos2d::Sprite::createWithTexture(CurrentSprite->getTexture(), CurrentFrame) };
			Bleed->setPosition(CurrentFrame.size.width * 0.5f, CurrentFrame.size.height * 0.5f);
			Bleed->setScale((CurrentFrame.size.width + 2.0f) / CurrentFrame.size.width, (CurrentFrame.size.height + 2.0f) / CurrentFrame.size.height);
			Bleed->setOpacity(static_cast<uint8_t>(Look.EdgeBleedOpacity * 255.0f));
			CurrentSprite->addChild(Bleed, -1, BleedTag);
		}
		DrawSides(InMask, InOpenBelow);
		return;
	}
	for (int Row = 0; Row < CurrentSize; ++Row)
	{
		for (int Column = 0; Column < CurrentSize; ++Column)
		{
			const int CurrentHealth{ InMask.GetCellHealth(Column, Row) };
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
			auto CellSprite{ cocos2d::Sprite::createWithTexture(CurrentSprite->getTexture(), Part) };
			CellSprite->setPosition((Column + 0.5f) * CellWidth, (Row + 0.5f) * CellHeight);
			// A pixel of overlap hides the seams the camera's fractional positions open between cell sprites.
			CellSprite->setScale((CellWidth + 1.0f) / CellWidth, (CellHeight + 1.0f) / CellHeight);
			if (Look.EdgeBleedOpacity > 0.0f && !bJustBroke)
			{
				// A see-through copy one texel larger each way pokes past the block, so neighbouring blocks overlap softly.
				auto Bleed{ cocos2d::Sprite::createWithTexture(CurrentSprite->getTexture(), Part) };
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
	if (!bInMerged)
	{
		DrawSides(InMask, InOpenBelow);
	}
}

void WallView::DrawBuilding(const float InHealthShare, const int InSeed)
{
	auto* const Block = static_cast<cocos2d::Sprite*>(Bound);
	if (!Block || Look.RoofTexture.empty())
	{
		return;
	}
	GroundShadow::SetBuildingShare(*Block, InHealthShare);
	for (const int Tag : { InteriorTag, RoofTag, FrontTag })
	{
		while (cocos2d::Node* Old = Block->getChildByTag(Tag))
		{
			Old->removeFromParent();
		}
	}
	const cocos2d::Size Size{ Block->getTextureRect().size };
	// In the tilted looks the building is drawn as the camera sees it: the front face at the bottom of its tile, the roof
	// squashed into what is left above it. Straight down, the roof fills the whole tile.
	float FaceShare{ FrontShare };
	float RoofShare{ 1.0f };
	if (!Look.FrontTexture.empty())
	{
		const float WidthTiles{ std::max(0.5f, Size.width * Block->getScaleX() / TileSize) };
		const float Face{ GameContext::Get<DepthLook>().GetSettings().GetCamera().GetSideHeight(Look.BuildingHeight) };
		FaceShare = std::clamp(Face / WidthTiles, 0.05f, 0.45f);
		RoofShare = 1.0f - FaceShare;
	}
	const float RoofBase{ Look.FrontTexture.empty() ? 0.0f : FaceShare * Size.height };
	const float RoofHeight{ Size.height * RoofShare };
	if (!Look.InteriorTexture.empty())
	{
		if (auto* const Inside = cocos2d::Sprite::create(Look.InteriorTexture))
		{
			Inside->setPosition(Size.width * 0.5f, RoofBase + RoofHeight * 0.5f);
			Inside->setScale(Size.width / Inside->getContentSize().width, RoofHeight / Inside->getContentSize().height);
			Block->addChild(Inside, -2, InteriorTag);
		}
	}
	if (!Look.FrontTexture.empty())
	{
		if (auto* const Front = cocos2d::Sprite::create(Look.FrontTexture))
		{
			const float Height{ Size.height * FaceShare };
			Front->setAnchorPoint(cocos2d::Vec2(0.5f, 0.0f));
			Front->setPosition(Size.width * 0.5f, 0.0f);
			Front->setScale(Size.width / Front->getContentSize().width, Height / Front->getContentSize().height);
			Block->addChild(Front, 3, FrontTag);
		}
	}
	auto* const Whole = cocos2d::Sprite::create(Look.RoofTexture);
	if (!Whole || !Whole->getTexture())
	{
		return;
	}
	const cocos2d::Rect Frame{ Whole->getTextureRect() };
	const float CellW{ Frame.size.width / RoofCells };
	const float CellH{ Frame.size.height / RoofCells };
	const float HoleShare{ std::clamp((RoofIntactShare - InHealthShare) / RoofIntactShare, 0.0f, 1.0f) * RoofMaxHoles };
	for (int Row = 0; Row < RoofCells; ++Row)
	{
		for (int Column = 0; Column < RoofCells; ++Column)
		{
			// Holes grow in blobs: a cell is more likely gone when its neighbours are, so the roof tears instead of speckling.
			const unsigned Hash{ static_cast<unsigned>((Column / 2) * 73856093 ^ (Row / 2) * 19349663 ^ InSeed * 83492791) };
			const float Roll{ static_cast<float>((Hash >> 8) % 1000) / 1000.0f };
			if (Roll < HoleShare)
			{
				continue;
			}
			const cocos2d::Rect Part(Frame.origin.x + Column * CellW, Frame.origin.y + (RoofCells - 1 - Row) * CellH, CellW, CellH);
			auto* const Piece = cocos2d::Sprite::createWithTexture(Whole->getTexture(), Part);
			Piece->setPosition((Column + 0.5f) * Size.width / RoofCells, RoofBase + (Row + 0.5f) * RoofHeight / RoofCells);
			Piece->setScale((Size.width / RoofCells + 1.0f) / CellW, (RoofHeight / RoofCells + 1.0f) / CellH);
			Block->addChild(Piece, 2, RoofTag);
		}
	}
}

void WallView::DrawSides(const model::CellGrid& InMask, const std::uint32_t InOpenBelow)
{
	if (!Look.bSideFace)
	{
		return;
	}
	auto* const Block = static_cast<cocos2d::Sprite*>(Bound);
	const cocos2d::Rect Frame{ Block->getTextureRect() };
	const cocos2d::Size Size{ Frame.size };
	const int Side{ InMask.GetCellsPerSide() };
	const cocos2d::Size Cell(Size.width / Side, Size.height / Side);
	for (int Column = 0; Column < Side; ++Column)
	{
		for (int Row = 0; Row < Side; ++Row)
		{
			const bool bOpen{ Row == 0 ? (InOpenBelow & (1u << Column)) != 0 : InMask.GetCellHealth(Column, Row - 1) <= 0 };
			if (!bOpen || InMask.GetCellHealth(Column, Row) <= 0)
			{
				continue;
			}
			// never taller than what still stands above this edge
			int Standing{ 1 };
			while (Row + Standing < Side && InMask.GetCellHealth(Column, Row + Standing) > 0)
			{
				++Standing;
			}
			const float Height{ std::min(Size.height * SideShare, Standing * Cell.height) };
			// The same pixels it covers (a texture rect runs downwards from the top), so the columns line up exactly.
			const cocos2d::Rect Part(Frame.origin.x + Column * Cell.width, Frame.origin.y + Size.height - Row * Cell.height - Height, Cell.width, Height);
			cocos2d::Sprite* const Piece = cocos2d::Sprite::createWithTexture(Block->getTexture(), Part);
			Piece->setColor(SideColor);
			Piece->setPosition((Column + 0.5f) * Cell.width, Row * Cell.height + Height * 0.5f);
			Piece->setScaleX((Cell.width + 1.0f) / Cell.width);
			Block->addChild(Piece, SideZ, SideTag);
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
	const cocos2d::Vec2 Position{ Layer->convertToNodeSpace(Owner->convertToWorldSpace(InCell.getPosition())) };
	const cocos2d::Vec2 Center{ Owner->getPosition() };
	InCell.retain();
	InCell.removeFromParent();
	InCell.setPosition(Position);
	Layer->addChild(&InCell, view::cocos::GetZOrder(model::RenderLayer::Debris));
	InCell.release();

	cocos2d::Vec2 Around{ Position - Center };
	Around = Around.isZero() ? cocos2d::Vec2(0.0f, 1.0f) : Around.getNormalized();
	cocos2d::Vec2 Outward{ Heading.isZero() ? Around : Heading * Look.DebrisForwardShare + Around * (1.0f - Look.DebrisForwardShare) };
	Outward = Outward.isZero() ? Around : Outward.getNormalized();
	Outward.rotate(cocos2d::Vec2::ZERO, model::VisualRandom().Float(-0.6f, 0.6f));
	const float Distance{ Look.DebrisDistance * model::VisualRandom().Float(0.6f, 1.0f) };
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
	const PieceShape Shape{ Shapes[model::VisualRandom().Int(0, static_cast<int>(std::size(Shapes)) - 1)] };
	const cocos2d::Rect Cell{ InCell.getTextureRect() };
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
	const float Distance{ Look.DebrisDistance * model::VisualRandom().Float(0.8f, 1.6f) };
	const float Turn{ model::VisualRandom().Float(-120.0f, 120.0f) };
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
		GroundShadow::Release(*Bound);
		if (!Look.RoofTexture.empty())
		{
			GroundShadow::LeaveRuin(*Bound, Look.BigPieceStaySeconds + Look.DebrisSeconds * 2.0f);
		}
		Bound->removeChildByTag(BleedTag);
		while (cocos2d::Node* const Face = Bound->getChildByTag(SideTag))
		{
			Face->removeFromParent();
		}
	}
	if (Look.BreakPieces > 0 && Bound)
	{
		// a tank wreck going: it breaks into the same pieces the tank did, but very dark
		if (auto* const Hull = dynamic_cast<cocos2d::Sprite*>(Bound))
		{
			effects::HullPieces Pieces;
			Pieces.Grid = 3;
			Pieces.Count = Look.BreakPieces;
			Pieces.Distance = Look.DebrisDistance;
			Pieces.Seconds = Look.DebrisSeconds;
			Pieces.HoldSeconds = Look.BigPieceStaySeconds;
			Pieces.Tint = cocos2d::Color3B(40, 36, 32);
			Pieces.Brightness = Look.BreakPiecesBrightness;
			effects::ThrowHullPieces(*Hull, Pieces);
		}
		while (cocos2d::Node* const Cell = Bound->getChildByTag(CellSpriteTag))
		{
			Cell->removeFromParent();
		}
		return;
	}
	// The roof goes down with the walls: its pieces fly like the cells.
	while (Bound)
	{
		cocos2d::Node* const Piece = Bound->getChildByTag(RoofTag);
		if (!Piece)
		{
			break;
		}
		Piece->setTag(CellSpriteTag);
	}
	if (Bound)
	{
		Bound->removeChildByTag(InteriorTag);
		Bound->removeChildByTag(FrontTag);
	}
	while (Bound)
	{
		auto* const Cell = static_cast<cocos2d::Sprite*>(Bound->getChildByTag(CellSpriteTag));
		if (!Cell)
		{
			break;
		}
		Cell->setTag(cocos2d::Node::INVALID_TAG);
		const cocos2d::Size Size{ static_cast<cocos2d::Sprite*>(Bound)->getTextureRect().size };
		const cocos2d::Vec2 At{ Cell->getPosition() };
		const float NearX{ std::min(At.x, Size.width - At.x) / std::max(1.0f, Size.width) };
		const float NearY{ std::min(At.y, Size.height - At.y) / std::max(1.0f, Size.height) };
		const bool bCorner{ Look.RoofTexture.empty() ? false : (NearX < RubbleCornerShare && NearY < RubbleCornerShare) };
		if (bCorner && model::VisualRandom().Float(0.0f, 1.0f) < RubbleKeepChance)
		{
			LeaveRubble(*Cell);
			continue;
		}
		ThrowDebris(*Cell);
	}
}

void WallView::LeaveRubble(cocos2d::Sprite& InCell)
{
	cocos2d::Node* const Owner = InCell.getParent();
	cocos2d::Node* const Layer = Owner ? Owner->getParent() : nullptr;
	if (!Layer)
	{
		InCell.removeFromParent();
		return;
	}
	const cocos2d::Vec2 Position{ Layer->convertToNodeSpace(Owner->convertToWorldSpace(InCell.getPosition())) };
	InCell.retain();
	InCell.removeFromParent();
	InCell.setPosition(Position);
	Layer->addChild(&InCell, view::cocos::GetZOrder(model::RenderLayer::Debris));
	InCell.release();
	InCell.setColor(cocos2d::Color3B(110, 100, 92));
	InCell.setRotation(model::VisualRandom().Float(-25.0f, 25.0f));
	InCell.setScale(InCell.getScale() * model::VisualRandom().Float(0.7f, 1.0f));
	GroundShadow::Attach(InCell, model::EDepthCaster::Wreck);
}

} // namespace game::view::cocos
