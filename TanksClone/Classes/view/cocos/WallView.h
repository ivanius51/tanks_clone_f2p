#pragma once

#include <cstdint>

#include <string>

#include "cocos2d.h"

#include "model/base/JsonValue.h"
#include "model/base/MathTypes.h"
#include "model/physics/CellGrid.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
/** How a wall looks when it chips: one sprite per standing cell, flying debris for broken cells. */
struct WallLook
{
	float DebrisSeconds{ 0.45f };
	float EdgeBleedOpacity{ 0.0f };
	float DebrisDistance{ 0.0f };
	float DebrisLingerSeconds{ 0.0f };
	float DebrisForwardShare{ 0.0f };
	float BigPieceChance{ 0.0f };
	float BigPieceStaySeconds{ 0.0f };
	/** Above 0: the block breaks into this many pieces cut from its frame (a tank wreck going), very dark, instead of flying cells. */
	int BreakPieces{ 0 };
	float BreakPiecesBrightness{ 0.35f };
	/** Shows a front face where nothing stands below. */
	bool bSideFace{ false };
	/** A building's layers under and over the walls (same size as the wall texture); empty = none. */
	std::string RoofTexture;
	std::string InteriorTexture;
	/** The front of the building, drawn along its lower edge when the camera is tilted. */
	std::string FrontTexture;
	/** How tall the building stands, in tiles: the front face on screen is this times the camera's cos(pitch). */
	float BuildingHeight{ 1.0f };
	/** The tint a wall about to blow up heats to. */
	cocos2d::Color3B HeatColor{ 210, 75, 50 };
};

/** The look a wall's config asks for, in the active art style. */
WallLook ReadWallLook(const model::JsonValue::Object& InData);

class WallView
{
public:
	WallLook Look;

	/** The node the wall is drawn on; null once the visual is gone. */
	void Bind(cocos2d::Node* InNode);
	cocos2d::Node* GetNode() const { return Bound; }
	/** Rebuilds the cell sprites from the mask; cells in InBroken fly away from InHeading. */
	/** Bit N of InOpenBelow is set when nothing stands under cell column N of the block, so its front face shows. */
	void Draw(const model::CellGrid& InMask, bool bInMerged, const TArray<model::CellCoord>& InBroken, const model::Vec2f& InHeading, std::uint32_t InOpenBelow);
	/** Draws the inside and the roof; the roof loses pieces as InHealthShare drops, so the inside shows through. */
	void DrawBuilding(float InHealthShare, int InSeed);
	/** Throws every remaining cell of the wall as debris. */
	void ThrowAllDebris();

private:
	/** Covers the lowest standing cell of every open side with its slice of the front face. */
	void DrawSides(const model::CellGrid& InMask, std::uint32_t InOpenBelow);
	void ThrowDebris(cocos2d::Sprite& InCell);
	/** A fallen building's piece stays where it lay, darkened and turned, as the wreck at its corners. */
	void LeaveRubble(cocos2d::Sprite& InCell);
	void ThrowBigPiece(cocos2d::Sprite& InCell, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InHeading);

	cocos2d::Vec2 Heading;
	cocos2d::Node* Bound{ nullptr };
};
} // namespace game::view::cocos
