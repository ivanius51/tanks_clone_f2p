#include "game/ai/AiQueries.h"

#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/objects/Bullet.h"
#include "game/objects/Tank.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "model/GridPath.h"
#include "model/Random.h"
#include "templates/TContainers.h"
#include "ui/CocosConvert.h"

namespace game
{

namespace
{
	static_assert(static_cast<int>(ECommandType::MoveBack) == static_cast<int>(ECommandType::MoveForward) + 1
					  && static_cast<int>(ECommandType::MoveLeft) == static_cast<int>(ECommandType::MoveForward) + 2
					  && static_cast<int>(ECommandType::MoveRight) == static_cast<int>(ECommandType::MoveForward) + 3,
		"RandomMove picks from the contiguous range MoveForward..MoveRight");

	ECommandType MoveHorizontal(const float InDeltaX)
	{
		return InDeltaX > 0.0f ? ECommandType::MoveRight : ECommandType::MoveLeft;
	}

	ECommandType MoveVertical(const float InDeltaY)
	{
		return InDeltaY > 0.0f ? ECommandType::MoveForward : ECommandType::MoveBack;
	}
}

GameObject* AiQueries::FindBreakableAhead(const Tank& InOwner, const float InRange)
{
	if (!InOwner.GetVisual())
	{
		return nullptr;
	}
	const model::Vec2f From = InOwner.GetPosition();
	const model::Vec2f Direction = InOwner.GetDirection();
	const float HalfWidth = TileSize * 0.4f;
	GameObject* Nearest = nullptr;
	float NearestDistance = InRange;
	GameContext::Get<ObjectsFactory>().FindObjectIf([&](const FGameObjectHandle& InObject)
		{
		if (!InObject->GetVisual() || InObject->IsDestroying() || InObject->GetType() == EObjectType::Vehicle || InObject->GetTeam() == ETeam::Enemy)
		{
			return false;
		}
		const bool bMine = InObject->GetType() == EObjectType::Bullet && ObjectCast<Bullet>(InObject.Get())->GetVelocity().isZero();
		const bool bBlocker = InObject->GetType() == EObjectType::Wall && !InObject->IsPassable();
		if (!bMine && !bBlocker)
		{
			return false;
		}
		const model::Vec2f Delta = InObject->GetPosition() - From;
		const float Along = Delta.Dot(Direction);
		if (Along > 0.0f && Along < NearestDistance && std::fabs(Delta.Cross(Direction)) < HalfWidth)
		{
			NearestDistance = Along;
			Nearest = InObject.Get();
		}
		return false; });
	return Nearest && Nearest->IsDestroyable() ? Nearest : nullptr;
}

ECommandType AiQueries::MoveAlongPath(const Tank& InOwner, const cocos2d::Vec2& InTarget, int InBreakCost)
{
	return AiQueries::MoveAlongPath(InOwner, view::cocos::FromCocos(InTarget), InBreakCost);
}

ECommandType AiQueries::MoveAlongPath(const Tank& InOwner, const model::Vec2f& InTarget, const int InBreakCost)
{
	if (!InOwner.GetVisual())
	{
		return ECommandType::Undefined;
	}
	const auto CellOf = [](const model::Vec2f& InPoint)
	{
		return model::GridCell{ static_cast<int>(std::floor(InPoint.X / TileSize)), static_cast<int>(std::floor(InPoint.Y / TileSize)) };
	};
	const model::RectF Bounds = InOwner.GetBounds();
	model::GridPath Grid(static_cast<int>(Bounds.Size.X / TileSize), static_cast<int>(Bounds.Size.Y / TileSize));
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Grid, &CellOf](Wall& InObject)
		{
		if (InObject.GetVisual() && !InObject.IsDestroying() && !InObject.IsPassable())
		{
			Grid.Set(CellOf(InObject.GetPosition()), InObject.IsDestroyable() ? model::CellPass::Breakable : model::CellPass::Blocked);
		} });
	const model::GridCell From = CellOf(InOwner.GetPosition());
	const TArray<model::GridCell> Path = Grid.Find(From, CellOf(InTarget), InBreakCost);
	if (Path.IsEmpty())
	{
		return ECommandType::Undefined;
	}
	return MoveAlongMajorAxis(model::Vec2f(static_cast<float>(Path.Front().X - From.X), static_cast<float>(Path.Front().Y - From.Y)));
}

Tank* AiQueries::FindPlayer()
{
	return GameContext::GetPlayer();
}

Tank* AiQueries::FindVisiblePlayer(const Tank& InObserver)
{
	Tank* const Player = FindPlayer();
	if (!Player || !Player->IsConcealed() || !Player->GetVisual() || !InObserver.GetVisual())
	{
		return Player;
	}
	const float Distance = Player->GetPositionVec2().distance(InObserver.GetPositionVec2());
	return Distance <= Player->GetConcealSightTiles() * TileSize ? Player : nullptr;
}

Wall* AiQueries::FindBase()
{
	FWallHandle Found = GameContext::Get<ObjectsFactory>().FindObjectIf<Wall>([](Wall& InObject)
		{
		if (InObject.IsDestroying() || !InObject.GetVisual() || !InObject.IsBase())
		{
			return false;
		}
		return true; });

	return Found.Get();
}

Tank* AiQueries::FindNearestEnemy(const model::Vec2f& InFrom)
{
	Tank* Nearest = nullptr;
	float BestDistance = 0.0f;
	GameContext::Get<ObjectsFactory>().ForEachObject<Tank>([&](Tank& InTank)
	{
		if (InTank.GetTeam() != ETeam::Enemy || InTank.IsDestroying() || !InTank.GetVisual())
		{
			return;
		}
		const float Distance = InTank.GetPosition().DistanceTo(InFrom);
		if (!Nearest || Distance < BestDistance)
		{
			Nearest = &InTank;
			BestDistance = Distance;
		} 
	});
	return Nearest;
}

Tank* AiQueries::FindNearestEnemy(const cocos2d::Vec2& InFrom)
{
	return AiQueries::FindNearestEnemy(view::cocos::FromCocos(InFrom));
}

ECommandType AiQueries::RandomMove()
{
	const int First = static_cast<int>(ECommandType::MoveForward);
	const int Last = static_cast<int>(ECommandType::MoveRight);
	return static_cast<ECommandType>(model::GameRandom().Int(First, Last));
}

ECommandType AiQueries::MoveAlongMajorAxis(const model::Vec2f& InDelta)
{
	return std::fabs(InDelta.X) > std::fabs(InDelta.Y) ? MoveHorizontal(InDelta.X) : MoveVertical(InDelta.Y);
}

ECommandType AiQueries::MoveAlongMajorAxis(const cocos2d::Vec2& InDelta)
{
	return MoveAlongMajorAxis(view::cocos::FromCocos(InDelta));
}

ECommandType AiQueries::MoveAlongMinorAxis(const model::Vec2f& InDelta)
{
	return std::fabs(InDelta.X) < std::fabs(InDelta.Y) ? MoveHorizontal(InDelta.X) : MoveVertical(InDelta.Y);
}

ECommandType AiQueries::MoveAlongMinorAxis(const cocos2d::Vec2& InDelta)
{
	return MoveAlongMinorAxis(view::cocos::FromCocos(InDelta));
}

} // namespace game
