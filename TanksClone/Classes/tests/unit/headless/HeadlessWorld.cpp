#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/HeadlessWorld.h"

#include <algorithm>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "game/ResourceManifest.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "model/base/ResourceTable.h"
#include "services/ResourceManager.h"
#include "game/level/LevelLoader.h"
#include "model/progression/DifficultyBook.h"
#include "ports/IMergedWalls.h"
#include "model/base/ConfigNode.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
HeadlessWorld::HeadlessWorld()
	: Views(TileSize)
{
	ObjectsFactory& Factory{ GameContext::Get<ObjectsFactory>() };
	Previous = Factory.GetViewFactory();
	Factory.SetViewFactory(Views);
}

HeadlessWorld::~HeadlessWorld()
{
	DestroyAll();
	ObjectsFactory& Factory{ GameContext::Get<ObjectsFactory>() };
	Factory.ClearPool();
	if (Previous)
	{
		Factory.SetViewFactory(*Previous);
	}
}

void HeadlessWorld::DestroyAll()
{
	TArray<FGameObjectHandle> Left;
	GameContext::Get<ObjectsFactory>().FindObjectIf([&Left](const FGameObjectHandle& InObject)
		{
			Left.PushBack(InObject);
			return false; });
	for (FGameObjectHandle& Object : Left)
	{
		if (Object)
		{
			Object->Destroy();
		}
	}
	headless::NullObjectVisual::FlushPendingDetaches();
}

std::string HeadlessWorld::PathOf(const model::ResourceId& InId, const model::ResourceKind InKind)
{
	return GameContext::Get<ResourceManager>().ResolvePath(InId, InKind).ToString();
}

std::string HeadlessWorld::PlayerTankPath()
{
	return PathOf(ids::configs::PlayerTank, model::ResourceKind::Config);
}

Vehicle* HeadlessWorld::CreateTank(TestContext& InContext, const std::string& InConfig)
{
	auto CurrentTank{ GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(InConfig, GetLayer()) };
	InContext.Expect(CurrentTank != nullptr, "tank " + InConfig + " is created");
	return CurrentTank.Get();
}

Vehicle* HeadlessWorld::CreateTankAt(TestContext& InContext, const std::string& InConfig, const model::Vec2f& InPosition)
{
	Vehicle* CurrentTank{ CreateTank(InContext, InConfig) };
	if (CurrentTank)
	{
		CurrentTank->SetPosition(InPosition);
		CurrentTank->SetBounds(model::RectF(0, 0, GridColumns * TileSize, GridRows * TileSize));
	}
	return CurrentTank;
}

Vehicle* HeadlessWorld::CreateArmedPlayer(TestContext& InContext, const std::string_view InWeaponId)
{
	Vehicle* CurrentTank{ CreateTankAt(InContext, PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
	if (!CurrentTank)
	{
		return nullptr;
	}
	InContext.Expect(CurrentTank->UnlockWeapon(InWeaponId), std::string(InWeaponId) + " unlocks");
	CurrentTank->SelectWeapon(CurrentTank->GetWeaponCount() - 1);
	InContext.Expect(CurrentTank->GetActiveWeapon().Id == InWeaponId, std::string(InWeaponId) + " is active");
	return CurrentTank;
}

Wall* HeadlessWorld::CreateWall(TestContext& InContext, const std::string& InConfig, const model::Vec2f& InPosition)
{
	const model::IConfigNode& ConfigData{ GameContext::Get<ConfigReader>().GetConfig(InConfig) };
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(InPosition));
	Overrides.InsertOrAssign("texture_path", model::JsonValue(ResourceManifest::GetTilesetFrame("field", ConfigData.GetValueOr("texture_path", ""))));
	auto CurrentWall{ GameContext::Get<ObjectsFactory>().CreateFromConfig<Wall>(InConfig, GetLayer(), Overrides) };
	InContext.Expect(CurrentWall != nullptr, "wall " + InConfig + " is created");
	return CurrentWall.Get();
}

void HeadlessWorld::Advance(const float InSeconds)
{
	for (float Time = 0.0f; Time < InSeconds; Time += FrameTime)
	{
		headless::NullObjectVisual::RunPendingDetaches();
		GameContext::Get().Tick(FrameTime * 1000.0f);
		GameContext::Get<PhysicsManager>().BeginFrame();
		GameContext::Get<ObjectsFactory>().UpdateAll(FrameTime);
	}
}

// Rect of a box in a wall's cells: column/row 0 is the wall's bottom-left cell.
model::RectF CellsRect(const Wall& InWall, const float InLeft, const float InBottom, const float InRight, const float InTop)
{
	const model::RectF Box{ InWall.GetCollisionRect() };
	const float Cell{ Box.Size.X / InWall.GetMask().GetCellsPerSide() };
	return model::RectF(Box.GetMinX() + InLeft * Cell, Box.GetMinY() + InBottom * Cell, (InRight - InLeft) * Cell, (InTop - InBottom) * Cell);
}

float OverlapArea(const Vehicle& InFirst, const Vehicle& InSecond)
{
	const model::RectF A{ InFirst.GetCollisionRect() };
	const model::RectF B{ InSecond.GetCollisionRect() };
	const float CurrentWidth{ std::min(A.GetMaxX(), B.GetMaxX()) - std::max(A.GetMinX(), B.GetMinX()) };
	const float CurrentHeight{ std::min(A.GetMaxY(), B.GetMaxY()) - std::max(A.GetMinY(), B.GetMinY()) };
	return CurrentWidth > 0.0f && CurrentHeight > 0.0f ? CurrentWidth * CurrentHeight : 0.0f;
}

int CountBullets()
{
	int Count{ 0 };
	GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&Count](Bullet&)
		{ ++Count; });
	return Count;
}
} // namespace game::tests
