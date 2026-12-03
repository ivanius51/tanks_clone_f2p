#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <optional>
#include <utility>

#include "templates/TContainers.h"
#include "tests/framework/EngineSandbox.h"
#include "tests/unit/headless/HeadlessHelpers.h"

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

inline constexpr float FrameTime = 1.0f / 60.0f;

std::string PathOf(const model::ResourceId& InId, model::ResourceKind InKind);
std::string PlayerTankPath();
Vehicle* CreateTank(TestContext& InContext, const std::string& InConfig);
Vehicle* CreateTankAt(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition);
Wall* CreateWall(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition);
model::RectF CellsRect(const Wall& InWall, const float InLeft, const float InBottom, const float InRight, const float InTop);
float OverlapArea(const Vehicle& InFirst, const Vehicle& InSecond);
void CheckChippedWallCells(TestContext& InContext);
void Advance(float InSeconds);
int CountBullets();
Vehicle* CreateArmedPlayer(TestContext& InContext, std::string_view InWeaponId);


bool HasFrame(const std::string& InFrame);
TArray<std::string> FramesOf(const std::string& InConfigId);
void ExpectFrames(TestContext& InContext, const TArray<std::string>& InFrames, const std::string& InWhere);
} // namespace game::tests
