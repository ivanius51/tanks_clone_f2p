#include "game/objects/Wall.h"

#include <algorithm>
#include <iterator>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ObjectCast.h"
#include "core/ResourceIds.h"
#include "game/EventReport.h"
#include "game/ObjectsFactory.h"
#include "game/objects/Vehicle.h"
#include "services/AudioManager.h"
#include "services/ProfileManager.h"
#include "templates/TContainers.h"
#include "model/progression/DifficultyBook.h"
#include "ports/IMergedWalls.h"
#include "ports/IAudioOutput.h"

namespace game
{
namespace
{
	/** The depth of a carve that goes through the whole tile (a tile is four quarters). */
	constexpr float WholeTileQuarters{ 4.0f };
}


namespace
{
}

FWallHandle Wall::Create()
{
	FWallHandle CurrentWall(new Wall());
	return CurrentWall->Build() ? CurrentWall : nullptr;
}

bool Wall::Build()
{
	const bool bResult{ PhysicsObject::Build() };
	SetType(EObjectType::Wall);
	return bResult;
}

void Wall::Configure(const model::JsonValue::Object& InData)
{
	PhysicsObject::Configure(InData);
	Body = model::GridBody(DataConverter::GetInt(InData, "cells", 4), DataConverter::GetInt(InData, "cell_health", 1));
	WallCells = DataConverter::GetInt(InData, "wall_cells", 0);
	DoorCells = DataConverter::GetInt(InData, "door_cells", 0);
	Body.GetMask().Hollow(WallCells);
	Body.GetMask().Door(WallCells, DoorCells);
	CollapseDamage = DataConverter::GetInt(InData, "collapse_damage", 0);
	bBase = DataConverter::GetBool(InData, "base", false);
	model::EMergeMaterial Material;
	EMergeMaterial.Reset();
	if (model::TileMergeSettings::FindMaterial(DataConverter::GetString(InData, "merge", ""), Material))
	{
		EMergeMaterial.Set(Material);
	}
	Contents = DataConverter::GetString(InData, "contents", "");
	DropTable = DataConverter::GetString(InData, "drop_table", "");
	BlastRadius = DataConverter::GetFloat(InData, "blast_radius_tiles", 0.0f) * TileSize;
	BlastDamage = DataConverter::GetInt(InData, "blast_damage", 0);
	bBreakBlast = DataConverter::GetBool(InData, "break_blast", bBreakBlast);
	BreakEffect = DataConverter::GetString(InData, "break_effect", "");
	PartEffect = DataConverter::GetString(InData, "part_effect", "");
	CrumbleCells = DataConverter::GetInt(InData, "crumble_cells", 0);
	CrumbleMargin = DataConverter::GetFloat(InData, "crumble_margin_tiles", 0.0f) * TileSize;
	const float Lifetime{ DataConverter::GetFloat(InData, "lifetime_seconds", 0.0f) };
	ExpiryBlastRadius = DataConverter::GetFloat(InData, "expiry_blast_radius_tiles", 0.0f) * TileSize;
	ExpiryBlastDamage = DataConverter::GetInt(InData, "expiry_blast_damage", 0);
	WarningEffect = DataConverter::GetString(InData, "warning_effect", "");
	WarningInterval = std::max(0.05f, DataConverter::GetFloat(InData, "warning_interval_seconds", WarningInterval));
	WarningSeconds = std::clamp(DataConverter::GetFloat(InData, "warning_seconds", 0.0f), 0.0f, std::max(0.0f, Lifetime));
	WarningBeats = static_cast<int>(WarningSeconds / WarningInterval);
	// The wall is not placed yet: the timer starts now and finds out when it fires.
	if (Lifetime > 0.0f)
	{
		LifetimeHandle = GameContext::Get<model::Scheduler>().After(Lifetime - WarningBeats * WarningInterval, [this]()
			{ Warn(); });
	}
	Redraw();
}

const std::string& Wall::GetContents() const
{
	return Contents;
}

void Wall::Warn()
{
	if (IsDestroying())
	{
		return;
	}
	if (WarningBeats <= 0)
	{
		Expire();
		return;
	}
	if (GetVisual())
	{
		if (WarningBeats == static_cast<int>(WarningSeconds / WarningInterval))
		{
			GetVisual()->PlayHeating(WarningSeconds);
		}
		if (!WarningEffect.empty())
		{
			PlayEffect(WarningEffect, GetPosition(), model::Vec2f());
		}
	}
	--WarningBeats;
	LifetimeHandle = GameContext::Get<model::Scheduler>().After(WarningInterval, [this]()
		{ Warn(); });
}

void Wall::Expire()
{
	if (IsDestroying())
	{
		return;
	}
	if (ExpiryBlastRadius <= 0.0f || ExpiryBlastDamage <= 0)
	{
		Destroy();
		return;
	}
	// Left alone to the end it goes off like a barrel; shot apart before that, it only breaks.
	BlastRadius = ExpiryBlastRadius;
	BlastDamage = ExpiryBlastDamage;
	Kill();
}

bool Wall::IsExplosive() const
{
	return BlastRadius > 0.0f && BlastDamage > 0;
}

const std::string& Wall::GetDropTable() const
{
	return DropTable;
}

bool Wall::IsBase() const
{
	return bBase;
}

void Wall::SetMergeView(ports::IMergedWalls* const InView)
{
	MergeView = InView;
	if (!MergeView || !IsInWorld() || MergeView->GetSubdivision() % GetMask().GetCellsPerSide() != 0
		|| !MergeView->ToCell(GetPosition(), MergeColumn, MergeRow))
	{
		MergeView = nullptr;
		return;
	}
	UpdateMergeView();
	Redraw();
}

void Wall::UpdateMergeView()
{
	if (!MergeView || !EMergeMaterial.Has())
	{
		return;
	}
	const int Side{ MergeView->GetSubdivision() };
	for (int Row = 0; Row < Side; ++Row)
	{
		for (int Column = 0; Column < Side; ++Column)
		{
			const int MaskColumn{ Column * GetMask().GetCellsPerSide() / Side };
			const int MaskRow{ (Side - 1 - Row) * GetMask().GetCellsPerSide() / Side };
			const float Amount{ !IsDestroying() && GetMask().IsSolid(MaskColumn, MaskRow) ? 1.0f : 0.0f };
			MergeView->SetCell(MergeColumn * Side + Column, MergeRow * Side + Row, EMergeMaterial.Get(), Amount);
		}
	}
}

Wall::~Wall()
{
	GameContext::Get<model::Scheduler>().Cancel(LifetimeHandle);
	if (PhysicsBody.IsValid())
	{
		GameContext::Get<PhysicsManager>().Forget(PhysicsBody);
		GameContext::Get<PhysicsManager>().GetWorld().DestroyBody(PhysicsBody);
	}
}

void Wall::OnDestroying()
{
	if (PhysicsBody.IsValid())
	{
		GameContext::Get<PhysicsManager>().GetWorld().SetEnabled(PhysicsBody, false);
	}
}

void Wall::SyncBody() const
{
	EnsureBody();
}

bool Wall::EnsureBody() const
{
	if (PhysicsBody.IsValid())
	{
		return true;
	}
	if (!IsInWorld())
	{
		return false;
	}
	const model::RectF Box{ GetCollisionRect() };
	model::BodyDef Definition;
	Definition.Type = model::BodyType::Static;
	Definition.BodyShape.Kind = model::ShapeKind::Grid;
	Definition.BodyShape.Size = Box.Size;
	Definition.BodyShape.Anchor = model::Vec2f(0.0f, 0.0f);
	Definition.BodyShape.GridCellsPerSide = Body.GetMask().GetCellsPerSide();
	Definition.BodyShape.GridCellHealth = Body.GetMask().GetFullCellHealth();
	Definition.BodyShape.GridWallCells = WallCells;
	Definition.BodyShape.GridDoorCells = DoorCells;
	Definition.Profile.ObjectType = model::CollisionChannel::WorldStatic;
	Definition.Position = Box.Origin;
	Definition.Group = static_cast<unsigned>(GetTeam()) + 1;
	PhysicsManager& Physics{ GameContext::Get<PhysicsManager>() };
	PhysicsBody = Physics.GetWorld().CreateBody(Definition);
	Physics.Listen(PhysicsBody, const_cast<Wall*>(this));
	Physics.Bind(PhysicsBody, const_cast<Wall*>(this));
	return true;
}

const model::CellGrid& Wall::GetMask() const
{
	if (EnsureBody())
	{
		return *GameContext::Get<PhysicsManager>().GetWorld().GetGrid(PhysicsBody);
	}
	return Body.GetMask();
}

float Wall::GetCellSize() const
{
	return Body.GetCellSize(GetCollisionRect());
}

bool Wall::Blocks(const model::RectF& InRect) const
{
	return EnsureBody() ? GameContext::Get<PhysicsManager>().GetWorld().TestOverlap(PhysicsBody, InRect) : Body.Blocks(GetCollisionRect(), InRect);
}

bool Wall::BlocksCircle(const model::Vec2f& InCenter, const float InRadius) const
{
	return EnsureBody() ? GameContext::Get<PhysicsManager>().GetWorld().TestOverlapCircle(PhysicsBody, InCenter, InRadius) : PhysicsObject::BlocksCircle(InCenter, InRadius);
}

bool Wall::SweepHit(const model::Vec2f& InFrom, const model::Vec2f& InTo, const model::Vec2f& InHalf, float& OutFraction) const
{
	if (!EnsureBody())
	{
		return false;
	}
	return GameContext::Get<PhysicsManager>().GetWorld().SweepBody(PhysicsBody, InFrom, InTo, InHalf, OutFraction);
}

int Wall::Chip(const model::RectF& InArea, const model::HitSide InSide, const float InDepth, const int InDamage, const bool bInBreaksStone, const int InBulletDamage, const bool bInAbandoned)
{
	if (IsDestroying() || (!IsDestroyable() && !bInBreaksStone))
	{
		return 0;
	}
	const model::RectF Box{ GetCollisionRect() };
	// What is left of a worn wall is a few crumbs a small bullet would take many shots to find: a shot that lands close takes them all.
	model::RectF Area{ InArea };
	float Depth{ InDepth };
	int Damage{ InDamage };
	if (CrumbleCells > 0 && GetMask().CountSolid() <= CrumbleCells && Area.Inflated(CrumbleMargin).Intersects(Box))
	{
		Area = Area.Inflated(CrumbleMargin);
		Depth = WholeTileQuarters;
		Damage = std::max(Damage, GetMask().GetFullCellHealth());
	}
	if (!Area.Intersects(Box))
	{
		return 0;
	}
	if (!EnsureBody())
	{
		return 0;
	}
	// whoever chips it last is behind what its fall or blast does next
	SetAbandonedDamage(bInAbandoned);
	if (IsBuilding())
	{
		// Every side wears the same pool, whoever shoots and from wherever (inside included).
		const int BuildingDamage{ std::max(std::max(InBulletDamage, InDamage), 1) };
		const int Standing{ IsDestroyable() && BuildingDamage >= GetHealth() ? GetMask().CountSolid() : 0 };
		ApplyDamage(BuildingDamage, GetLastDamageSource());
		if (GetHealth() <= 0)
		{
			return Standing;
		}
		// The roof tears open as the pool drains, whether or not a cell fell.
		Redraw();
	}
	PhysicsManager& Physics{ GameContext::Get<PhysicsManager>() };
	const model::GridCarveResult Result{ Physics.GetWorld().Carve(PhysicsBody, Area, InSide, Depth, Damage) };
	Physics.Pump();
	const int Removed{ Result.Removed };
	if (Removed > 0)
	{
		events::Report("wall.chipped");
	}
	return Removed;
}

void Wall::OnCarved(const model::CarveEvent& InEvent)
{
	if (IsDestroying())
	{
		return;
	}
	DebrisHeading = InEvent.Result.Heading;
	BrokenCells = InEvent.Result.BrokenCells;
	Redraw();
	RedrawAbove();
	if (!BrokenCells.IsEmpty())
	{
		LastPartSpot = GetCellsCenter(BrokenCells);
	}
	if (InEvent.bEmptied)
	{
		events::Report("wall.destroyed");
		Kill();
	}
	else if (GetVisual() && !PartEffect.empty() && !BrokenCells.IsEmpty())
	{
		PlayEffect(PartEffect, LastPartSpot, DebrisHeading);
	}
	bChipped = true;
	BrokenCells.Clear();
}

void Wall::Redraw()
{
	if (IsBuilding() && GetVisual())
	{
		GetVisual()->DrawBuilding(static_cast<float>(GetHealth()) / static_cast<float>(GetMaxHealth()), static_cast<int>(GetCollisionRect().Origin.X * 7.0f + GetCollisionRect().Origin.Y * 13.0f));
	}
	if (MergeView)
	{
		UpdateMergeView();
	}
	// Asked first: looking at a neighbour may create its body, which moves the grids a reference points at.
	const std::uint32_t OpenBelow{ FindOpenBelow() };
	if (GetVisual())
	{
		GetVisual()->DrawWall(GetMask(), MergeView != nullptr, BrokenCells, DebrisHeading, OpenBelow);
	}
}

Wall* Wall::FindNeighbour(const float InRows) const
{
	const model::RectF Box{ GetCollisionRect() };
	Wall* Found{ nullptr };
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&](Wall& InOther)
		{
				if (&InOther == this || InOther.IsDestroying() || !InOther.IsInWorld())
				{
					return;
				}
				const model::RectF Other{ InOther.GetCollisionRect() };
				if (std::abs(Other.Origin.X - Box.Origin.X) < 1.0f && std::abs(Other.Origin.Y - (Box.Origin.Y + InRows * Box.Size.Y)) < 1.0f)
				{
					Found = &InOther;
				} });
	return Found;
}

std::uint32_t Wall::FindOpenBelow() const
{
	if (MergeView || !GetVisual() || !GetVisual()->ShowsOpenSides())
	{
		return 0;
	}
	std::uint32_t Open{ ~0u };
	if (const Wall* const Below = FindNeighbour(-1.0f))
	{
		const int Mine{ GetMask().GetCellsPerSide() };
		// the neighbour's grid is taken after ours, so nothing moves it while it is read
		const model::CellGrid& Mask{ Below->GetMask() };
		const int Theirs{ Mask.GetCellsPerSide() };
		for (int Column = 0; Column < Mine; ++Column)
		{
			if (Mask.GetCellHealth(Column * Theirs / Mine, Theirs - 1) > 0)
			{
				Open &= ~(1u << Column);
			}
		}
	}
	return Open;
}

void Wall::RedrawAbove()
{
	// What stands higher up may now show (or lose) its front face.
	if (MergeView || !IsInWorld())
	{
		return;
	}
	if (Wall* const Above = FindNeighbour(1.0f))
	{
		Above->Redraw();
	}
}

model::Vec2f Wall::GetCellsCenter(const TArray<model::CellCoord>& InCells) const
{
	const model::RectF Box{ GetCollisionRect() };
	const float Cell{ GetCellSize() };
	model::Vec2f Sum;
	for (const model::CellCoord& Coord : InCells)
	{
		Sum += model::Vec2f(Box.Origin.X + (static_cast<float>(Coord.Column) + 0.5f) * Cell, Box.Origin.Y + (static_cast<float>(Coord.Row) + 0.5f) * Cell);
	}
	return InCells.IsEmpty() ? GetPosition() : Sum / static_cast<float>(InCells.Size());
}

void Wall::OnKilled()
{
	if (IsBuilding() && GetHealth() == 0)
	{
		events::Report("building.collapsed");
	}
	if (MergeView)
	{
		UpdateMergeView();
	}
	RedrawAbove();
	if (GetVisual())
	{
		GetVisual()->ThrowWallDebris();
		// The block going all at once gets the big effect where it stood; one finished off after being worn down only
		// shows its last cells falling.
		if (bChipped && !PartEffect.empty())
		{
			PlayEffect(PartEffect, LastPartSpot, DebrisHeading);
		}
		else if (!BreakEffect.empty())
		{
			PlayEffect(BreakEffect, GetPosition(), DebrisHeading);
		}
		if (bBreakBlast || IsExplosive())
		{
			PlayExplosion(GetPosition(), IsExplosive());
		}
	}
	if (IsInWorld() && CollapseDamage > 0)
	{
		const model::RectF Inside{ GetCollisionRect() };
		TArray<Vehicle*> Trapped;
		GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
			{
					const model::Vec2f At{ InTank.GetPosition() };
					if (!InTank.IsDestroying() && InTank.IsInWorld() && At.X >= Inside.Origin.X && At.X <= Inside.Origin.X + Inside.Size.X && At.Y >= Inside.Origin.Y && At.Y <= Inside.Origin.Y + Inside.Size.Y)
					{
						Trapped.PushBack(&InTank);
					} });
		for (Vehicle* const Victim : Trapped)
		{
			Victim->ApplyDamage(CollapseDamage, GetLastDamageSource());
		}
	}
	if (IsInWorld() && IsExplosive())
	{
		const model::Vec2f Center{ GetPosition() };
		TArray<Vehicle*> Victims;
		GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
			{
					if (!InTank.IsDestroying() && InTank.IsInWorld() && InTank.GetPosition().DistanceTo(Center) <= BlastRadius)
					{
						Victims.PushBack(&InTank);
					} });
		for (Vehicle* const Victim : Victims)
		{
			Victim->ApplyDamage(BlastDamage, GetLastDamageSource());
		}
	}
	GameContext::Get<AudioManager>().Play(ids::sounds::WallBreak);
}

} // namespace game
