#pragma once

#include <string>

#include "cocos2d.h"

#include "game/objects/Vehicle.h"

namespace game::view::cocos
{
class CocosObjectVisual;

/** A frozen player tank drawn in a menu: on a stage node of its own, over a widget's "tank" slot. */
class TankPreview
{
public:
	/** An empty stage at preview size; add it to the screen, then make its tank. */
	static cocos2d::Node* CreateStage();
	static FVehicleHandle CreateTank(cocos2d::Node& InStage, int InColorSlot, const std::string& InName);
	/** Moves the stage so the tank sits in the middle of the slot. InScene is the stage's parent. */
	static void Center(cocos2d::Node& InScene, cocos2d::Node& InSlot, cocos2d::Node& InStage, const FVehicleHandle& InTank);
};
} // namespace game::view::cocos
