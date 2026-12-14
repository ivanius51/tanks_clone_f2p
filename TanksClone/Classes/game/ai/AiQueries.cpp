#include "game/ai/AiQueries.h"

#include <cmath>

#include "core/GameConstants.h"
#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "model/physics/GridPath.h"
#include "model/base/Random.h"
#include "templates/TContainers.h"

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

Wall* AiQueries::FindSolidAhead(const Vehicle& InOwner, const float InRange, float& OutDistance)
{
	OutDistance = InRange;
	if (!InOwner.IsInWorld())
	{
		return nullptr;
	}
	return FindSolidFrom(InOwner.GetPosition(), InOwner.GetDirection(), OutDistance);
}

Wall* AiQueries::FindSolidFrom(const model::Vec2f& From, const model::Vec2f& Direction, float& OutDistance)
{
	const float Half{ TileSize * 0.12f };
	Wall* Nearest{ nullptr };
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&](Wall& InWall)
		{
		if (!InWall.IsInWorld() || InWall.IsDestroying() || InWall.IsPassable())
		{
			return;
		}
		float Fraction{ 1.0f };
		if (InWall.SweepHit(From, From + Direction * OutDistance, model::Vec2f(Half, Half), Fraction))
		{
			OutDistance *= Fraction;
			Nearest = &InWall;
		} });
	return Nearest;
}

bool AiQueries::IsShieldedAhead(const Vehicle& InOwner, const float InDistance)
{
	const WeaponDef& Weapon{ InOwner.GetActiveWeapon() };
	if (Weapon.bLobbed)
	{
		return false;
	}
	float Distance{ 0.0f };
	const Wall* const Solid = FindSolidAhead(InOwner, InDistance, Distance);
	if (!Solid || Solid->IsDestroyable())
	{
		return false;
	}
	const model::JsonValue& Bullet{ GameContext::Get<ConfigReader>().GetObjectData(Weapon.BulletConfig).Values };
	return !(Bullet.IsObject() && Bullet.GetMembers().Find("breaks_stone") && Bullet.GetMembers().Find("breaks_stone")->AsBool(false));
}

bool AiQueries::IsAllyAhead(const Vehicle& InOwner, const float InRange, const float InTolerance)
{
	if (!InOwner.IsInWorld())
	{
		return false;
	}
	float WallDistance{ 0.0f };
	FindSolidAhead(InOwner, InRange, WallDistance);
	const model::Vec2f From{ InOwner.GetPosition() };
	const model::Vec2f Direction{ InOwner.GetDirection() };
	bool bFound{ false };
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
		{
		if (bFound || &InTank == &InOwner || InTank.IsDestroying() || !InTank.IsInWorld() || InTank.GetTeam() != InOwner.GetTeam())
		{
			return;
		}
		const model::Vec2f Delta{ InTank.GetPosition() - From };
		const float Along{ Delta.Dot(Direction) };
		bFound = Along > 0.0f && Along < WallDistance && std::fabs(Delta.Cross(Direction)) < InTolerance; });
	return bFound;
}

GameObjectState* AiQueries::FindBreakableAhead(const Vehicle& InOwner, const float InRange)
{
	if (!InOwner.IsInWorld())
	{
		return nullptr;
	}
	const model::Vec2f From{ InOwner.GetPosition() };
	const model::Vec2f Direction{ InOwner.GetDirection() };
	const float HalfWidth{ TileSize * 0.4f };
	GameObjectState* Nearest{ nullptr };
	float NearestDistance{ InRange };
	GameContext::Get<ObjectsFactory>().FindObjectIf([&](const FGameObjectHandle& InObject)
		{
		if (!InObject->IsInWorld() || InObject->IsDestroying() || InObject->GetType() == EObjectType::Vehicle || InObject->GetTeam() == ETeam::Enemy)
		{
			return false;
		}
		const bool bMine{ InObject->GetType() == EObjectType::Bullet && ObjectCast<Bullet>(InObject.Get())->GetVelocity().IsZero() };
		const bool bBlocker{ InObject->GetType() == EObjectType::Wall && !InObject->IsPassable() };
		if (!bMine && !bBlocker)
		{
			return false;
		}
		if (bBlocker)
		{
			return false;
		}
		const model::Vec2f Delta{ InObject->GetPosition() - From };
		const float Along{ Delta.Dot(Direction) };
		if (Along > 0.0f && Along < NearestDistance && std::fabs(Delta.Cross(Direction)) < HalfWidth)
		{
			NearestDistance = Along;
			Nearest = InObject.Get();
		}
		return false; });
	// The solid cells decide, not the wall's centre: a carved gap lets the shot through, a stone cell in front shields what is behind.
	float WallDistance{ 0.0f };
	Wall* const Solid = FindSolidAhead(InOwner, NearestDistance, WallDistance);
	if (Solid)
	{
		Nearest = Solid;
	}
	return Nearest && Nearest->IsDestroyable() ? Nearest : nullptr;
}

namespace
{
	// Cells count from the playfield's corner, so a playfield that does not start at the world origin still lines up.
	model::GridCell CellOf(const model::Vec2f& InPoint, const model::Vec2f& InOrigin)
	{
		return model::GridCell{ static_cast<int>(std::floor((InPoint.X - InOrigin.X) / TileSize)), static_cast<int>(std::floor((InPoint.Y - InOrigin.Y) / TileSize)) };
	}

	model::Vec2f CentreOf(const model::GridCell& InCell, const model::Vec2f& InOrigin)
	{
		return model::Vec2f(InOrigin.X + (InCell.X + 0.5f) * TileSize, InOrigin.Y + (InCell.Y + 0.5f) * TileSize);
	}

	// The wall's solid cells that stand inside a grid cell, away from its edges (touching an edge is not blocking).
	constexpr float CellInset{ 4.0f };

	constexpr float PathAlignTolerance{ 8.0f };
	constexpr float PathCentredTolerance{ 2.5f };
}

model::GridCell AiQueries::CellAt(const Vehicle& InOwner, const model::Vec2f& InPoint)
{
	return CellOf(InPoint, InOwner.GetBounds().Origin);
}

model::GridPath AiQueries::BuildPathGrid(const Vehicle& InOwner)
{
	const model::RectF Bounds{ InOwner.GetBounds() };
	const model::Vec2f Origin{ Bounds.Origin };
	model::GridPath Grid(static_cast<int>(Bounds.Size.X / TileSize), static_cast<int>(Bounds.Size.Y / TileSize));
	// Water and other floors the tank cannot enter stop it as hard as a wall, so the path must not cross them.
	for (int Y = 0; Y < Grid.GetHeight(); ++Y)
	{
		for (int X = 0; X < Grid.GetWidth(); ++X)
		{
			if (InOwner.CannotCrossGroundAt(CentreOf(model::GridCell{ X, Y }, Bounds.Origin)))
			{
				Grid.Set(model::GridCell{ X, Y }, model::CellPass::Blocked);
			}
		}
	}
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Grid, &Origin](Wall& InObject)
		{
		if (!InObject.IsInWorld() || InObject.IsDestroying() || InObject.IsPassable())
		{
			return;
		}
		const model::CellPass Pass{ InObject.IsDestroyable() ? model::CellPass::Breakable : model::CellPass::Blocked };
		const model::RectF Box{ InObject.GetCollisionRect() };
		const model::GridCell Low{ CellOf(Box.Origin, Origin) };
		const model::GridCell High{ CellOf(Box.Origin + Box.Size, Origin) };
		for (int Y = Low.Y; Y <= High.Y; ++Y)
		{
			for (int X = Low.X; X <= High.X; ++X)
			{
				const model::GridCell Cell{ X, Y };
				const model::RectF Inner(Origin.X + X * TileSize + CellInset, Origin.Y + Y * TileSize + CellInset, TileSize - CellInset * 2.0f, TileSize - CellInset * 2.0f);
				if (Grid.Contains(Cell) && InObject.Blocks(Inner) && Grid.Get(Cell) != model::CellPass::Blocked)
				{
					Grid.Set(Cell, Pass);
				}
			}
		} });
	// An enemy mine is stone to the path until it goes off.
	GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InMine)
		{
		if (!InMine.IsDestroying() && InMine.IsInWorld() && InMine.IsMine() && InMine.GetTeam() != InOwner.GetTeam())
		{
			Grid.Set(CellOf(InMine.GetPosition(), Origin), model::CellPass::Blocked);
		} });
	return Grid;
}

TArray<model::GridCell> AiQueries::FindPath(const Vehicle& InOwner, const model::Vec2f& InTarget, const int InBreakCost)
{
	if (!InOwner.IsInWorld())
	{
		return {};
	}
	const model::Vec2f Origin{ InOwner.GetBounds().Origin };
	return BuildPathGrid(InOwner).Find(CellOf(InOwner.GetPosition(), Origin), CellOf(InTarget, Origin), InBreakCost);
}

ECommandType AiQueries::MoveAlongPath(const Vehicle& InOwner, const model::Vec2f& InTarget, const int InBreakCost, const bool bInCentre, const ECommandType InPrevious)
{
	return StepAlongPath(InOwner, FindPath(InOwner, InTarget, InBreakCost), bInCentre, InPrevious);
}

float AiQueries::ClearingLane(const Vehicle& InOwner, const model::Vec2f& InStep)
{
	// The tank is a circle as wide as its hull, a shot cuts a strip of a quarter tile: once the centre shot has cut its channel, the lanes beside it clear what is left of the gap.
	constexpr float LaneWidth{ TileSize * 0.25f };
	const model::RectF Hull{ InOwner.GetCollisionRect() };
	const int Lanes{ static_cast<int>(std::min(Hull.Size.X, Hull.Size.Y) * 0.5f / LaneWidth) };
	const model::Vec2f Centre{ CentreOf(CellAt(InOwner, InOwner.GetPosition()), InOwner.GetBounds().Origin) };
	const model::Vec2f Side(-InStep.Y, InStep.X);
	const auto CutsAt = [&](const int InLane)
	{
		float Distance = TileSize * 1.25f;
		const Wall* const Solid = FindSolidFrom(Centre + Side * (InLane * LaneWidth), InStep, Distance);
		return Solid && Solid->IsDestroyable();
	};
	if (CutsAt(0))
	{
		return 0.0f;
	}
	for (int Lane = 1; Lane <= Lanes; ++Lane)
	{
		if (CutsAt(-Lane))
		{
			return -Lane * LaneWidth;
		}
		if (CutsAt(Lane))
		{
			return Lane * LaneWidth;
		}
	}
	return 0.0f;
}

ECommandType AiQueries::StepAlongPath(const Vehicle& InOwner, const TArray<model::GridCell>& Path, const bool bInCentre, const ECommandType InPrevious)
{
	if (Path.IsEmpty())
	{
		return ECommandType::Undefined;
	}
	const model::GridCell From{ CellAt(InOwner, InOwner.GetPosition()) };
	const model::Vec2f Step(static_cast<float>(Path.Front().X - From.X), static_cast<float>(Path.Front().Y - From.Y));
	// The path is cells, the tank is a body: centre it in its cell across the step first, or its side catches the corner of the next cell's wall.
	const model::Vec2f Centre{ CentreOf(From, InOwner.GetBounds().Origin) };
	// A breakable wall in the step is cut in lanes the width of the hull, then the tank centres again and drives through.
	const float Lane{ bInCentre ? ClearingLane(InOwner, Step) : 0.0f };
	const model::Vec2f Off{ InOwner.GetPosition() - Centre - model::Vec2f(-Step.Y, Step.X) * Lane };
	// Once centring, go on until close; starting it needs a larger miss. Otherwise the tank flips between centring and stepping.
	const bool bStepsSideways{ std::fabs(Step.X) > std::fabs(Step.Y) };
	const bool bCentring{ bStepsSideways ? (InPrevious == ECommandType::MoveForward || InPrevious == ECommandType::MoveBack)
										 : (InPrevious == ECommandType::MoveLeft || InPrevious == ECommandType::MoveRight) };
	const float Tolerance{ bCentring ? PathCentredTolerance : PathAlignTolerance };
	if (bInCentre && bStepsSideways && std::fabs(Off.Y) > Tolerance)
	{
		return Off.Y > 0.0f ? ECommandType::MoveBack : ECommandType::MoveForward;
	}
	if (bInCentre && !bStepsSideways && std::fabs(Off.X) > Tolerance)
	{
		return Off.X > 0.0f ? ECommandType::MoveLeft : ECommandType::MoveRight;
	}
	return MoveAlongMajorAxis(Step);
}

Vehicle* AiQueries::FindPlayer()
{
	return GameContext::GetPlayer();
}

Vehicle* AiQueries::FindVisiblePlayer(const Vehicle& InObserver)
{
	Vehicle* const Main = FindPlayer();
	// The main player as seen alone: what the enemies hunted before there were allies.
	Vehicle* Seen{ Main };
	if (Main && Main->IsConcealed() && Main->IsInWorld() && InObserver.IsInWorld())
	{
		const float Distance{ Main->GetPosition().DistanceTo(InObserver.GetPosition()) };
		Seen = Distance <= Main->GetConcealSightTiles() * TileSize ? Main : nullptr;
	}
	if (!InObserver.IsInWorld())
	{
		return Seen;
	}
	// An ally of the player's team that the observer can see may be nearer than the main player.
	Vehicle* Nearest{ Seen };
	float BestDistance{ Seen ? Seen->GetPosition().DistanceTo(InObserver.GetPosition()) : 0.0f };
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
		{
		if (&InTank == Main || InTank.GetTeam() != ETeam::Player || InTank.IsDestroying() || !InTank.IsInWorld())
		{
			return;
		}
		const float Distance{ InTank.GetPosition().DistanceTo(InObserver.GetPosition()) };
		if (InTank.IsConcealed() && Distance > InTank.GetConcealSightTiles() * TileSize)
		{
			return;
		}
		if (!Nearest || Distance < BestDistance)
		{
			Nearest = &InTank;
			BestDistance = Distance;
		} });
	return Nearest;
}

Wall* AiQueries::FindBase()
{
	FWallHandle Found = GameContext::Get<ObjectsFactory>().FindObjectIf<Wall>([](Wall& InObject)
		{
		if (InObject.IsDestroying() || !InObject.IsInWorld() || !InObject.IsBase())
		{
			return false;
		}
		return true; });

	return Found.Get();
}

Vehicle* AiQueries::FindNearestEnemy(const model::Vec2f& InFrom, const Vehicle* const InPreferred)
{
	constexpr float PreferredSlack{ 1.6f };
	Vehicle* Nearest{ nullptr };
	Vehicle* Preferred{ nullptr };
	float PreferredDistance{ 0.0f };
	float BestDistance{ 0.0f };
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
		{
		if (InTank.GetTeam() != ETeam::Enemy || InTank.IsDestroying() || !InTank.IsInWorld())
		{
			return;
		}
		const float Distance{ InTank.GetPosition().DistanceTo(InFrom) };
		if (&InTank == InPreferred)
		{
			Preferred = &InTank;
			PreferredDistance = Distance;
		}
		if (!Nearest || Distance < BestDistance)
		{
			Nearest = &InTank;
			BestDistance = Distance;
		} });
	return Preferred && PreferredDistance <= BestDistance * PreferredSlack ? Preferred : Nearest;
}

ECommandType AiQueries::RandomMove()
{
	return RandomMove(model::GameRandom());
}

ECommandType AiQueries::RandomMove(model::Random& InOutRandom)
{
	const int First{ static_cast<int>(ECommandType::MoveForward) };
	const int Last{ static_cast<int>(ECommandType::MoveRight) };
	return static_cast<ECommandType>(InOutRandom.Int(First, Last));
}

ECommandType AiQueries::MoveAlongMajorAxis(const model::Vec2f& InDelta)
{
	return std::fabs(InDelta.X) > std::fabs(InDelta.Y) ? MoveHorizontal(InDelta.X) : MoveVertical(InDelta.Y);
}

ECommandType AiQueries::MoveAlongMinorAxis(const model::Vec2f& InDelta)
{
	return std::fabs(InDelta.X) < std::fabs(InDelta.Y) ? MoveHorizontal(InDelta.X) : MoveVertical(InDelta.Y);
}

} // namespace game
