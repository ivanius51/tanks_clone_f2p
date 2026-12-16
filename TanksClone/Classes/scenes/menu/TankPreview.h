#pragma once

#include <string>

#include "cocos2d.h"

#include "game/objects/Vehicle.h"

namespace game::view::cocos
{
class CocosObjectVisual;

/** Which part of a preview tank a swap moves: all of it, or only the hull or only the turret. */
enum class TankPreviewPart
{
	Whole,
	Hull,
	Turret
};

/** A frozen player tank drawn in a menu: on a stage node of its own, over a widget's "tank" slot. */
class TankPreview
{
public:
	/** An empty stage at preview size; add it to the screen, then make its tank. */
	static cocos2d::Node* CreateStage();
	static FVehicleHandle CreateTank(cocos2d::Node& InStage, int InColorSlot, const std::string& InName);
	/** The hatch pictures of the turret: frame 1 is open, frame HatchFrames closed. */
	static constexpr int HatchFrames{ 6 };
	/** Shows one hatch picture at once; a turret that is not the plain dome (or an atlas without the pictures) stays as it is. */
	static void SetHatch(const FVehicleHandle& InTank, int InFrame);
	/** Plays the hatch from open to closed, or back, over a short time. */
	static void PlayHatch(const FVehicleHandle& InTank, bool bInOpen);
	/**
	 * Poses the tank's hull and turret on their own: each part is offset sideways (in stage units of the screen, as the stage is
	 * placed) and has its own opacity. The turret stays where the hull is unless InTurretOffset says otherwise. A tank without a
	 * turret node (a headless one) takes InHullOpacity for all of it.
	 */
	static void PosePart(const FVehicleHandle& InTank, float InHullOpacity, float InTurretOpacity, float InTurretOffset, float InStageScale);
	/** Moves the stage so the tank sits in the middle of the slot. InScene is the stage's parent. */
	static void Center(cocos2d::Node& InScene, cocos2d::Node& InSlot, cocos2d::Node& InStage, const FVehicleHandle& InTank);
};
} // namespace game::view::cocos
