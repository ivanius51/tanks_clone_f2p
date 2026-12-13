#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/ObjectCastHeadlessTests.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ObjectCast.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/objects/GameObject.h"
#include "game/objects/MovableObject.h"
#include "game/objects/PhysicsObject.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "viewmodel/GameObjectState.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/HeadlessWorld.h"

namespace game::tests
{
void AddObjectCastHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("ObjectCast: casts by the object type, without dynamic_cast", [](TestContext& InContext)
		{
		HeadlessWorld World;
			Vehicle* Player{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
			Wall* Brick{ World.CreateWall(InContext, "configs/objects/spawnables/walls/brick.json", model::Vec2f(TileSize / 2, TileSize / 2)) };
			if (!Player || !Brick)
			{
				return;
			}
			GameObjectState* PlayerObject{ Player };
			GameObjectState* WallObject{ Brick };
			const GameObjectState* ConstWallObject{ Brick };
			InContext.Expect(ObjectCast<Vehicle>(PlayerObject) == Player, "a tank is a tank");
			InContext.Expect(ObjectCast<MovableObject>(PlayerObject) != nullptr, "a tank is movable");
			InContext.Expect(ObjectCast<PhysicsObject>(WallObject) != nullptr, "a wall is a physics object");
			InContext.Expect(ObjectCast<Vehicle>(WallObject) == nullptr, "a wall is not a tank");
			InContext.Expect(ObjectCast<MovableObject>(ConstWallObject) == nullptr, "a wall is not movable (const)");
			InContext.Expect(ObjectCast<Wall>(static_cast<GameObjectState*>(nullptr)) == nullptr, "nullptr stays nullptr");

			const THandle<GameObjectState> PlayerHandle(Player);
			const THandle<GameObjectState> WallHandle(Brick);
			const THandle<Vehicle> PlayerTankHandle{ ObjectCast<Vehicle>(PlayerHandle) };
			const THandle<Vehicle> WallTankHandle{ ObjectCast<Vehicle>(WallHandle) };
			InContext.Expect(PlayerTankHandle.Get() == Player, "a tank handle casts to a tank handle");
			InContext.Expect(WallTankHandle == nullptr, "a wall handle does not cast to a tank handle"); });

	InSuite.Add("ObjectsFactory: typed search looks only at the type asked for", [](TestContext& InContext)
		{
		HeadlessWorld World;
			Vehicle* Player{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
			if (!Player)
			{
				return;
			}
			InContext.Expect(GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(PlayerName.View()) != nullptr, "the player is found as a tank");
			InContext.Expect(GameContext::Get<ObjectsFactory>().FindObject<Wall>(PlayerName.View()) == nullptr, "the player is not found as a wall");
			int TankCount{ 0 };
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&TankCount](Vehicle&) { ++TankCount; });
			InContext.Expect(TankCount >= 1, "ForEachObject<Tank> visits the tank"); });
}
} // namespace game::tests
