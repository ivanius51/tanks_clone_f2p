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

	/** The node the wall is drawn on; null once the visual is gone. */
	void Bind(cocos2d::Node* InNode);
	cocos2d::Node* GetNode() const { return Bound; }
	/** Rebuilds the cell sprites from the mask; cells in InBroken fly away from InHeading. */
	void Draw(const model::CellGrid& InMask, bool bInMerged, const TArray<model::CellCoord>& InBroken, const model::Vec2f& InHeading);
	/** Throws every remaining cell of the wall as debris. */
	void ThrowAllDebris();

private:
	void ThrowDebris(cocos2d::Sprite& InCell);
	void ThrowBigPiece(cocos2d::Sprite& InCell, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InHeading);

	cocos2d::Vec2 Heading;
	cocos2d::Node* Bound = nullptr;
};
} // namespace game::view::cocos
