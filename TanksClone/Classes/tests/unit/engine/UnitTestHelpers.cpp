#include "tests/unit/engine/UnitTestHelpers.h"
#include "tests/NodeOf.h"

#include <algorithm>

#include "2d/CCSpriteFrameCache.h"
#include "base/CCDirector.h"
#include "base/CCScheduler.h"
#include "base/ccUtils.h"

#include "core/ConfigReader.h"
#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/PhysicsManager.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "tests/framework/EngineSandbox.h"
#include "model/base/ResourceTable.h"
#include "services/ResourceHolder.h"
#include "services/ResourceManager.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
std::string PathOf(const model::ResourceId& InId, const model::ResourceKind InKind)
{
	return GameContext::Get<ResourceManager>().ResolvePath(InId, InKind).ToString();
}

std::string PlayerTankPath()
{
	return PathOf(ids::configs::PlayerTank, model::ResourceKind::Config);
}

Vehicle* CreateTank(TestContext& InContext, const std::string& InConfig)
{
	auto CurrentTank = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(InConfig, GetSandbox(InContext));
	InContext.Expect(CurrentTank != nullptr, "tank " + InConfig + " is created");
	return CurrentTank.Get();
}

Vehicle* CreateTankAt(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition)
{
	Vehicle* CurrentTank = CreateTank(InContext, InConfig);
	if (CurrentTank)
	{
		CurrentTank->SetPosition(model::Vec2f(InPosition.x, InPosition.y));
		CurrentTank->SetBounds(model::RectF(0, 0, GridColumns * TileSize, GridRows * TileSize));
	}
	return CurrentTank;
}

Vehicle* CreateArmedPlayer(TestContext& InContext, const std::string_view InWeaponId)
{
	Vehicle* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
	if (!CurrentTank)
	{
		return nullptr;
	}
	InContext.Expect(CurrentTank->UnlockWeapon(InWeaponId), std::string(InWeaponId) + " unlocks");
	CurrentTank->SelectWeapon(CurrentTank->GetWeaponCount() - 1);
	InContext.Expect(CurrentTank->GetActiveWeapon().Id == InWeaponId, std::string(InWeaponId) + " is active");
	return CurrentTank;
}


Wall* CreateWall(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition)
{
	const model::IConfigNode& ConfigData = GameContext::Get<ConfigReader>().GetConfig(InConfig);
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ InPosition.x, InPosition.y }));
	Overrides.InsertOrAssign("texture_path", model::JsonValue(ResourceManifest::GetTilesetFrame("field", ConfigData.GetValueOr("texture_path", ""))));
	auto CurrentWall = GameContext::Get<ObjectsFactory>().CreateFromConfig<Wall>(InConfig, GetSandbox(InContext), Overrides);
	InContext.Expect(CurrentWall != nullptr, "wall " + InConfig + " is created");
	return CurrentWall.Get();
}

// Rect of a box in a wall's cells: column/row 0 is the wall's bottom-left cell.
model::RectF CellsRect(const Wall& InWall, const float InLeft, const float InBottom, const float InRight, const float InTop)
{
	const model::RectF Box = InWall.GetCollisionRect();
	const float Cell = Box.Size.X / InWall.GetMask().GetCellsPerSide();
	return model::RectF(Box.GetMinX() + InLeft * Cell, Box.GetMinY() + InBottom * Cell, (InRight - InLeft) * Cell, (InTop - InBottom) * Cell);
}

float OverlapArea(const Vehicle& InFirst, const Vehicle& InSecond)
{
	const model::RectF A = InFirst.GetCollisionRect();
	const model::RectF B = InSecond.GetCollisionRect();
	const float CurrentWidth = std::min(A.GetMaxX(), B.GetMaxX()) - std::max(A.GetMinX(), B.GetMinX());
	const float CurrentHeight = std::min(A.GetMaxY(), B.GetMaxY()) - std::max(A.GetMinY(), B.GetMinY());
	return CurrentWidth > 0.0f && CurrentHeight > 0.0f ? CurrentWidth * CurrentHeight : 0.0f;
}

void CheckChippedWallCells(TestContext& InContext)
{
	const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
	Wall* CurrentWall = CreateWall(InContext, "configs/objects/spawnables/walls/brick.json", cocos2d::Vec2(TileSize / 2, TileSize / 2));
	if (!CurrentWall)
	{
		return;
	}
	const model::RectF Box = CurrentWall->GetCollisionRect();
	CurrentWall->Chip(model::RectF(Box.GetMinX(), Box.GetMinY() - 2.0f, TileSize, 3.0f), model::HitSide::Bottom, 2, 2, false);
	auto* const Visual = static_cast<cocos2d::Sprite*>(tests::NodeOf(*CurrentWall));
	const cocos2d::Size Content = Visual->getContentSize();
	int Standing = 0;
	int Inside = 0;
	int Shown = 0;
	for (cocos2d::Node* const Child : Visual->getChildren())
	{
		if (Child->getLocalZOrder() != 0 || !Child->isVisible())
		{
			continue;
		}
		++Standing;
		const cocos2d::Rect Bounds = Child->getBoundingBox();
		if (Bounds.getMinX() >= -1.0f && Bounds.getMinY() >= -1.0f && Bounds.getMaxX() <= Content.width + 1.0f && Bounds.getMaxY() <= Content.height + 1.0f)
		{
			++Inside;
		}
		if (Child->getOpacity() > 0 && Child->getDisplayedOpacity() > 0)
		{
			++Shown;
		}
	}
	int Solid = 0;
	const int Side = CurrentWall->GetMask().GetCellsPerSide();
	for (int Row = 0; Row < Side; ++Row)
	{
		for (int Column = 0; Column < Side; ++Column)
		{
			Solid += CurrentWall->GetMask().IsSolid(Column, Row) ? 1 : 0;
		}
	}
	InContext.Expect(Solid > 0 && Solid < Side * Side, "the wall is partly destroyed");
	InContext.ExpectEqual(Standing, Solid, "one sprite per standing cell");
	InContext.ExpectEqual(Inside, Standing, "every cell sprite lies inside the tile");
	InContext.ExpectEqual(Shown, Standing, "every cell sprite is visible");
}

void Advance(const float InSeconds)
{
	auto Scheduler = cocos2d::Director::getInstance()->getScheduler();
	const float SavedScale = Scheduler->getTimeScale();
	Scheduler->setTimeScale(1.0f);
	for (float Time = 0.0f; Time < InSeconds; Time += FrameTime)
	{
		GameContext::Get<PhysicsManager>().BeginFrame();
		GameContext::Get<ObjectsFactory>().UpdateAll(FrameTime);
		Scheduler->update(FrameTime);
	}
	Scheduler->setTimeScale(SavedScale);
}

int CountBullets()
{
	int Count = 0;
	GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&Count](Bullet&)
		{ ++Count; });
	return Count;
}

bool HasFrame(const std::string& InFrame)
{
	return cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(InFrame) != nullptr;
}

TArray<std::string> FramesOf(const std::string& InConfigId)
{
	const model::JsonValue::Object ConfigData = GameContext::Get<ObjectsFactory>().ReadValues(InConfigId);
	TArray<std::string> CurrentFrames;
	CurrentFrames.PushBack(DataConverter::GetString(ConfigData, "texture_path", ""));

	const model::JsonValue* const DamageFrames = ConfigData.Find("damage_frames");
	if (DamageFrames && DamageFrames->IsArray())
	{
		for (const model::JsonValue& CurrentFrame : DamageFrames->GetArray())
		{
			CurrentFrames.PushBack(CurrentFrame.AsString());
		}
	}

	const model::JsonValue* const Animation = ConfigData.Find("move_animation");
	if (Animation && Animation->IsObject())
	{
		const std::string Pattern = DataConverter::GetString(Animation->GetMembers(), "name", "");
		for (int Index = 1; Index <= DataConverter::GetInt(Animation->GetMembers(), "frames_count", 0); ++Index)
		{
			CurrentFrames.PushBack(cocos2d::StringUtils::format(Pattern.c_str(), Index));
		}
	}
	return CurrentFrames;
}

void ExpectFrames(TestContext& InContext, const TArray<std::string>& InFrames, const std::string& InWhere)
{
	for (const auto& CurrentFrame : InFrames)
	{
		InContext.Expect(HasFrame(CurrentFrame), InWhere + ": frame '" + CurrentFrame + "' is in a loaded atlas");
	}
}
} // namespace game::tests
