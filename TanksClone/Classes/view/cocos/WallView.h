#pragma once

#include "cocos2d.h"

#include "model/base/MathTypes.h"
#include "model/physics/CellGrid.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
/** How a wall looks when it chips: one sprite per standing cell, flying debris for broken cells. */
struct WallLook
{
	float DebrisSeconds = 0.45f;
	float EdgeBleedOpacity = 0.0f;
	float DebrisDistance = 0.0f;
	float DebrisLingerSeconds = 0.0f;
	float DebrisForwardShare = 0.0f;
	float BigPieceChance = 0.0f;
	float BigPieceStaySeconds = 0.0f;
};

class WallView
{
public:
	WallLook Look;

	/** Rebuilds the cell sprites of InNode from the mask; cells in InBroken fly away from InHeading. */
	void Draw(cocos2d::Node* InNode, const model::CellGrid& InMask, bool bInMerged, const TArray<model::CellCoord>& InBroken, const model::Vec2f& InHeading);
	/** Throws every remaining cell of the wall as debris. */
	void ThrowAllDebris(cocos2d::Node& InNode);

private:
	void ThrowDebris(cocos2d::Sprite& InCell);
	void ThrowBigPiece(cocos2d::Sprite& InCell, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InHeading);

	cocos2d::Vec2 Heading;
};
} // namespace game::view::cocos
