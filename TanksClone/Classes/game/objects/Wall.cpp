#include "game/objects/Wall.h"

#include <algorithm>
#include <iterator>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ObjectCast.h"
#include "core/ResourceIds.h"
#include "view/cocos/fx/Effects.h"
#include "game/EventReport.h"
#include "game/ObjectsFactory.h"
#include "game/objects/Vehicle.h"
#include "services/ArtStyle.h"
#include "services/AudioManager.h"
#include "services/DisplaySettings.h"
#include "services/ProfileManager.h"
#include "ui/CocosConvert.h"
#include "ui/TileMergeView.h"
#include "templates/TContainers.h"
#include "ui/RenderOrder.h"
#include "view/cocos/WallView.h"

namespace game
{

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
	const bool bResult = PhysicsObject::Build();
	SetType(EObjectType::Wall);
	return bResult;
}

void Wall::Configure(const model::JsonValue::Object& InData)
{
	PhysicsObject::Configure(InData);
	Body = model::GridBody(DataConverter::GetInt(InData, "cells", 4), DataConverter::GetInt(InData, "cell_health", 1));
	bBase = DataConverter::GetBool(InData, "base", false);
	bHasMergeMaterial = model::TileMergeSettings::FindMaterial(DataConverter::GetString(InData, "merge", ""), MergeMaterial);
	Contents = DataConverter::GetString(InData, "contents", "");
	DropTable = DataConverter::GetString(InData, "drop_table", "");
	BlastRadius = DataConverter::GetFloat(InData, "blast_radius_tiles", 0.0f) * TileSize;
	BlastDamage = DataConverter::GetInt(InData, "blast_damage", 0);
	View.Look.DebrisSeconds = DataConverter::GetFloat(InData, "debris_seconds", View.Look.DebrisSeconds);
	bBreakBlast = DataConverter::GetBool(InData, "break_blast", bBreakBlast);
	BreakEffect = DataConverter::GetString(InData, "break_effect", "");
	View.Look.bSideFace = DataConverter::GetBool(InData, "side_face", false) && GetActiveArtStyle().WallView != model::WallViewMode::TopDown;
	View.Look.EdgeBleedOpacity = DataConverter::GetFloat(InData, "edge_bleed_opacity", View.Look.EdgeBleedOpacity);
	View.Look.DebrisDistance = DataConverter::GetFloat(InData, "debris_distance_tiles", 0.4f) * TileSize;
	View.Look.DebrisLingerSeconds = DataConverter::GetFloat(InData, "debris_linger_seconds", 0.35f);
	View.Look.DebrisForwardShare = DataConverter::GetFloat(InData, "debris_forward_share", 0.7f);
	View.Look.BigPieceChance = DataConverter::GetFloat(InData, "big_piece_chance", 0.2f);
	View.Look.BigPieceStaySeconds = DataConverter::GetFloat(InData, "big_piece_stay_seconds", 4.0f);
	const float Lifetime = DataConverter::GetFloat(InData, "lifetime_seconds", 0.0f);
	if (Lifetime > 0.0f && GetVisual())
	{
		LifetimeHandle = GameContext::Get<model::Scheduler>().After(Lifetime, [this]()
			{ Destroy(); });
	}
	Redraw();
}

const std::string& Wall::GetContents() const
{
	return Contents;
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

void Wall::SetMergeView(view::cocos::TileMergeView* const InView)
{
	MergeView = InView;
	if (!MergeView || !GetVisual() || MergeView->GetSubdivision() % GetMask().GetCellsPerSide() != 0
		|| !MergeView->ToCell(view::cocos::ToCocos(GetPosition()), MergeColumn, MergeRow))
	{
		MergeView = nullptr;
		return;
	}
	UpdateMergeView();
	Redraw();
}

void Wall::UpdateMergeView()
{
	const int Side = MergeView->GetSubdivision();
	for (int Row = 0; Row < Side; ++Row)
	{
		for (int Column = 0; Column < Side; ++Column)
		{
			const int MaskColumn = Column * GetMask().GetCellsPerSide() / Side;
			const int MaskRow = (Side - 1 - Row) * GetMask().GetCellsPerSide() / Side;
			const float Amount = !IsDestroying() && GetMask().IsSolid(MaskColumn, MaskRow) ? 1.0f : 0.0f;
			MergeView->SetCell(MergeColumn * Side + Column, MergeRow * Side + Row, MergeMaterial, Amount);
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
	if (!GetVisual())
	{
		return false;
	}
	const model::RectF Box = GetCollisionRect();
	model::BodyDef Definition;
	Definition.Type = model::BodyType::Static;
	Definition.BodyShape.Kind = model::ShapeKind::Grid;
	Definition.BodyShape.Size = Box.Size;
	Definition.BodyShape.Anchor = model::Vec2f(0.0f, 0.0f);
	Definition.BodyShape.GridCellsPerSide = Body.GetMask().GetCellsPerSide();
	Definition.BodyShape.GridCellHealth = Body.GetMask().GetFullCellHealth();
	Definition.Profile.ObjectType = model::CollisionChannel::WorldStatic;
	Definition.Position = Box.Origin;
	Definition.Group = static_cast<unsigned>(GetTeam()) + 1;
	PhysicsManager& Physics = GameContext::Get<PhysicsManager>();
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

bool Wall::Blocks(const cocos2d::Rect& InRect) const
{
	return Blocks(view::cocos::FromCocos(InRect));
}

bool Wall::Blocks(const model::RectF& InRect) const
{
	return EnsureBody() ? GameContext::Get<PhysicsManager>().GetWorld().TestOverlap(PhysicsBody, InRect) : Body.Blocks(GetCollisionRect(), InRect);
}

bool Wall::SweepHit(const cocos2d::Vec2& InFrom, const cocos2d::Vec2& InTo, const cocos2d::Vec2& InHalf, float& OutFraction) const
{
	return SweepHit(view::cocos::FromCocos(InFrom), view::cocos::FromCocos(InTo), view::cocos::FromCocos(InHalf), OutFraction);
}

bool Wall::SweepHit(const model::Vec2f& InFrom, const model::Vec2f& InTo, const model::Vec2f& InHalf, float& OutFraction) const
{
	if (!EnsureBody())
	{
		return false;
	}
	return GameContext::Get<PhysicsManager>().GetWorld().SweepBody(PhysicsBody, InFrom, InTo, InHalf, OutFraction);
}

int Wall::Chip(const model::RectF& InArea, const model::HitSide InSide, const float InDepth, const int InDamage, const bool bInBreaksStone)
{
	if (IsDestroying() || (!IsDestroyable() && !bInBreaksStone))
	{
		return 0;
	}
	const model::RectF Box = GetCollisionRect();
	if (!InArea.Intersects(Box))
	{
		return 0;
	}
	if (!EnsureBody())
	{
		return 0;
	}
	PhysicsManager& Physics = GameContext::Get<PhysicsManager>();
	const model::GridCarveResult Result = Physics.GetWorld().Carve(PhysicsBody, InArea, InSide, InDepth, InDamage);
	Physics.Pump();
	const int Removed = Result.Removed;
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
	BrokenCells.Clear();
	RedrawAbove();
	if (InEvent.bEmptied)
	{
		events::Report("wall.destroyed");
		Kill();
	}
}

void Wall::BindView(cocos2d::Node* const InNode)
{
	View.Bind(InNode);
}

cocos2d::Node* Wall::GetViewNode() const
{
	return View.GetNode();
}

void Wall::OnVisualDetached()
{
	View.Bind(nullptr);
	GameObjectState::OnVisualDetached();
}

void Wall::Redraw()
{
	if (MergeView)
	{
		UpdateMergeView();
	}
	// Asked first: looking at a neighbour may create its body, which moves the grids a reference points at.
	const std::uint32_t OpenBelow = FindOpenBelow();
	View.Draw(GetMask(), MergeView != nullptr, BrokenCells, DebrisHeading, OpenBelow);
}

Wall* Wall::FindNeighbour(const float InRows) const
{
	const model::RectF Box = GetCollisionRect();
	Wall* Found = nullptr;
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&](Wall& InOther)
		{
		if (&InOther == this || InOther.IsDestroying() || !InOther.GetVisual())
		{
			return;
		}
		const model::RectF Other = InOther.GetCollisionRect();
		if (std::abs(Other.Origin.X - Box.Origin.X) < 1.0f && std::abs(Other.Origin.Y - (Box.Origin.Y + InRows * Box.Size.Y)) < 1.0f)
		{
			Found = &InOther;
		} });
	return Found;
}

std::uint32_t Wall::FindOpenBelow() const
{
	if (MergeView || !View.Look.bSideFace || !GetVisual())
	{
		return 0;
	}
	std::uint32_t Open = ~0u;
	if (const Wall* const Below = FindNeighbour(-1.0f))
	{
		const int Mine = GetMask().GetCellsPerSide();
		// the neighbour's grid is taken after ours, so nothing moves it while it is read
		const model::CellGrid& Mask = Below->GetMask();
		const int Theirs = Mask.GetCellsPerSide();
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
	if (!MergeView && GetVisual())
	{
		if (Wall* const Above = FindNeighbour(1.0f))
		{
			Above->Redraw();
		}
	}
}

void Wall::OnKilled()
{
	if (MergeView)
	{
		UpdateMergeView();
	}
	RedrawAbove();
	if (GetVisual())
	{
		View.ThrowAllDebris();
		if (!BreakEffect.empty())
		{
			PlayEffect(BreakEffect, GetPosition(), DebrisHeading);
		}
		if (bBreakBlast || IsExplosive())
		{
			PlayExplosion(GetPosition(), IsExplosive());
		}
	}
	if (GetVisual() && IsExplosive())
	{
		const cocos2d::Vec2 Center = view::cocos::ToCocos(GetPosition());
		TArray<Vehicle*> Victims;
		GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
			{
			if (!InTank.IsDestroying() && InTank.GetVisual() && view::cocos::ToCocos(InTank.GetPosition()).distance(Center) <= BlastRadius)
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
