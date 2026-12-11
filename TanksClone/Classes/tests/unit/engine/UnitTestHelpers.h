#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <optional>
#include <utility>

#include "templates/TContainers.h"
#include "tests/framework/EngineSandbox.h"
#include "tests/unit/headless/HeadlessHelpers.h"
#include "tests/unit/headless/HeadlessWorld.h"

namespace game
{
class Vehicle;
class Wall;
namespace model
{
	class ResourceId;
	enum class ResourceKind;
}
}

namespace cocos2d
{
class Vec2;
class Rect;
}

namespace game::tests
{


std::string PathOf(const model::ResourceId& InId, model::ResourceKind InKind);
std::string PlayerTankPath();
Vehicle* CreateTank(TestContext& InContext, const std::string& InConfig);
Vehicle* CreateTankAt(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition);
Wall* CreateWall(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition);
void CheckChippedWallCells(TestContext& InContext);
void Advance(float InSeconds);
Vehicle* CreateArmedPlayer(TestContext& InContext, std::string_view InWeaponId);


bool HasFrame(const std::string& InFrame);
TArray<std::string> FramesOf(const std::string& InConfigId);
void ExpectFrames(TestContext& InContext, const TArray<std::string>& InFrames, const std::string& InWhere);
} // namespace game::tests
