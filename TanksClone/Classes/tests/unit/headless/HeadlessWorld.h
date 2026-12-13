#pragma once

#include <string>
#include <string_view>

#include "game/headless/NullView.h"
#include "model/base/MathTypes.h"
#include "templates/TTemplateHelper.h"

namespace game::tests
{
class TestContext;
}

namespace game
{
class Vehicle;
class Wall;
namespace ports
{
	class IViewFactory;
}
namespace model
{
	class ResourceId;
	enum class ResourceKind;
}
} // namespace game

namespace game::tests
{
inline constexpr float FrameTime = 1.0f / 60.0f;

/**
 * Puts the null views under the objects factory for the length of a test and gives it the helpers the engine tests have
 * (CreateTankAt, CreateWall, Advance), with model positions. Leaves no object behind and puts the previous views back.
 */
class HeadlessWorld final : public FNonCopyableNonMovable
{
public:
	HeadlessWorld();
	~HeadlessWorld();

	ports::FViewLayer GetLayer() const { return Views.GetLayer(); }
	headless::NullViewFactory& GetViews() { return Views; }

	static std::string PathOf(const model::ResourceId& InId, model::ResourceKind InKind);
	static std::string PlayerTankPath();

	Vehicle* CreateTank(TestContext& InContext, const std::string& InConfig);
	Vehicle* CreateTankAt(TestContext& InContext, const std::string& InConfig, const model::Vec2f& InPosition);
	Vehicle* CreateArmedPlayer(TestContext& InContext, std::string_view InWeaponId);
	Wall* CreateWall(TestContext& InContext, const std::string& InConfig, const model::Vec2f& InPosition);

	/** Runs whole frames of FrameTime, as the engine tests do. */
	static void Advance(float InSeconds);

	/** Destroys every object that is left and lets their views detach. */
	static void DestroyAll();

private:
	headless::NullViewFactory Views;
	ports::IViewFactory* Previous{ nullptr };
};

model::RectF CellsRect(const Wall& InWall, float InLeft, float InBottom, float InRight, float InTop);
float OverlapArea(const Vehicle& InFirst, const Vehicle& InSecond);
int CountBullets();
} // namespace game::tests
