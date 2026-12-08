#include "game/objects/Bullet.h"

#include <algorithm>
#include <cmath>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "view/cocos/fx/Effects.h"
#include "game/EventReport.h"
#include "model/combat/BulletClash.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "services/AudioManager.h"
#include "templates/TContainers.h"
#include "ui/CocosConvert.h"

namespace game
{

namespace
{
	constexpr float DegreesToRadians = 3.14159265358979323846f / 180.0f;
	// Depth of the blast is counted in quarter tiles; the wall decides what one of its cells is.
	constexpr float ChipDepthUnit = TileSize / 4.0f;
	// The blast starts this far behind the contact point, so the face the bullet touched is inside it.
	constexpr float ContactSlack = 1.0f;
	// A bounced bullet steps off the wall so its next sweep does not start inside it.
	constexpr float BounceBackOff = 2.0f;
	// A lobbed shell looks this much bigger at the top of its arc.
	constexpr float LobScaleGain = 0.8f;

	constexpr float DefaultHitInsetTiles = 1.0f / 16.0f;
	constexpr int DefaultHitInsetSides = 1 << static_cast<int>(model::HitSide::Bottom);

	int ParseShotSides(const model::JsonValue& InList)
	{
		int Mask = 0;
		for (const model::JsonValue& Item : InList.GetArray())
		{
			const std::string Name = Item.AsString();
			if (Name == "up")
			{
				Mask |= 1 << static_cast<int>(model::HitSide::Bottom);
			}
			else if (Name == "down")
			{
				Mask |= 1 << static_cast<int>(model::HitSide::Top);
			}
			else if (Name == "right")
			{
				Mask |= 1 << static_cast<int>(model::HitSide::Left);
			}
			else if (Name == "left")
			{
				Mask |= 1 << static_cast<int>(model::HitSide::Right);
			}
		}
		return Mask;
	}

	model::HitSide SideFacing(const cocos2d::Vec2& InDirection)
	{
		if (std::fabs(InDirection.y) > std::fabs(InDirection.x))
		{
			return InDirection.y > 0.0f ? model::HitSide::Bottom : model::HitSide::Top;
		}
		return InDirection.x > 0.0f ? model::HitSide::Left : model::HitSide::Right;
	}

	constexpr float FlightEpsilon = 0.01f;
	constexpr float MineArmTime = 1.0f; // seconds before a mine can hurt its own side (the layer drives off it)

	cocos2d::Rect BlastArea(const cocos2d::Vec2& InContact, const cocos2d::Vec2& InDirection, const float InWidth, const float InDepth)
	{
		const cocos2d::Vec2 CurrentStart = InContact - InDirection * ContactSlack;
		const cocos2d::Vec2 End = InContact + InDirection * InDepth;
		const cocos2d::Vec2 Across(std::fabs(InDirection.y), std::fabs(InDirection.x));
		const cocos2d::Vec2 Low(std::min(CurrentStart.x, End.x), std::min(CurrentStart.y, End.y));
		const cocos2d::Vec2 High(std::max(CurrentStart.x, End.x), std::max(CurrentStart.y, End.y));
		const cocos2d::Vec2 Grow = Across * (InWidth / 2);
		return cocos2d::Rect(Low.x - Grow.x, Low.y - Grow.y, High.x - Low.x + 2 * Grow.x, High.y - Low.y + 2 * Grow.y);
	}
}

Bullet::~Bullet()
{
	if (FlightBody.IsValid())
	{
		GameContext::Get<PhysicsManager>().Forget(FlightBody);
		GameContext::Get<PhysicsManager>().GetWorld().DestroyBody(FlightBody);
	}
}

FBulletHandle Bullet::Create()
{
	FBulletHandle CurrentBullet(new Bullet());
	return CurrentBullet->Build() ? CurrentBullet : nullptr;
}

bool Bullet::Build()
{
	const bool bResult = PhysicsObject::Build();
	SetType(EObjectType::Bullet);
	SetPassable(true); // bullets never block vehicles
	StartUpdating();
	return bResult;
}

cocos2d::Vec2 Bullet::GetVelocity() const
{
	if (bLobbed || !GetVisual())
	{
		return cocos2d::Vec2::ZERO;
	}
	const float Radians = GetRotation() * DegreesToRadians;
	return cocos2d::Vec2(std::sin(Radians), std::cos(Radians)) * MoveSpeed;
}

void Bullet::Reinit()
{
	if (FlightBody.IsValid())
	{
		GameContext::Get<PhysicsManager>().Forget(FlightBody);
		GameContext::Get<PhysicsManager>().GetWorld().DestroyBody(FlightBody);
		FlightBody = model::BodyId();
	}
	PhysicsObject::Reinit();
	MoveSpeed = 500.0f;
	bExplodesOnHit = false;
	ChipWidth = 64.0f;
	ChipDepth = 2.0f;
	ChipDamage = 2;
	bBreaksStone = false;
	Range = 0.0f;
	EdgeEffect.clear();
	FadeEffect.clear();
	BlastEffect.clear();
	Travelled = 0.0f;
	BouncesLeft = 0;
	Lifetime = 0.0f;
	Age = 0.0f;
	bLobbed = false;
	bFriendlyFire = false;
	FriendlyFireShare = 1.0f;
	bClash = false;
	ClashHealth = 1;
	FiredFrom = cocos2d::Vec2();
	bFiredFromKnown = false;
	bSweptFromOrigin = false;
	bHasOrigin = false;
	Origin = cocos2d::Vec2();
	FlightDirection = cocos2d::Vec2();
	ImpactPoint = cocos2d::Vec2();
	HitInset = 0.0f;
	HitInsetSides = 0;
	BlastRadius = 0.0f;
	BaseScale = 1.0f;
	Lob = model::LobFlight();
}

void Bullet::Configure(const model::JsonValue::Object& InData)
{
	PhysicsObject::Configure(InData);
	MoveSpeed = DataConverter::GetFloat(InData, "speed", MoveSpeed) * DataConverter::GetFloat(InData, "speed_scale", 1.0f);
	bExplodesOnHit = DataConverter::GetBool(InData, "explosion_on_hit", false);
	bFriendlyFire = DataConverter::GetBool(InData, "friendly_fire", false);
	FriendlyFireShare = DataConverter::GetFloat(InData, "friendly_fire_share", FriendlyFireShare);
	bClash = DataConverter::GetBool(InData, "bullet_clash", bClash);
	ClashHealth = DataConverter::GetInt(InData, "bullet_health", ClashHealth);
	ChipWidth = DataConverter::GetFloat(InData, "chip_width", ChipWidth);
	ChipDepth = DataConverter::GetFloat(InData, "chip_depth", ChipDepth);
	ChipDamage = DataConverter::GetInt(InData, "chip_damage", ChipDamage);
	bBreaksStone = DataConverter::GetBool(InData, "breaks_stone", bBreaksStone);
	Range = DataConverter::GetFloat(InData, "range_tiles", 0.0f) * TileSize;
	EdgeEffect = DataConverter::GetString(InData, "edge_effect", EdgeEffect);
	FadeEffect = DataConverter::GetString(InData, "fade_effect", FadeEffect);
	BlastEffect = DataConverter::GetString(InData, "blast_effect", BlastEffect);
	BouncesLeft = DataConverter::GetInt(InData, "bounces", 0);
	Lifetime = DataConverter::GetFloat(InData, "lifetime", 0.0f);
	if (const model::JsonValue* const OriginValue = InData.Find("origin"))
	{
		Origin = DataConverter::ValueToVec2(*OriginValue);
		bHasOrigin = true;
		FiredFrom = Origin;
		bFiredFromKnown = true;
	}
	HitInset = DataConverter::GetFloat(InData, "hit_inset_tiles", DefaultHitInsetTiles) * TileSize;
	HitInsetSides = DefaultHitInsetSides;
	if (const model::JsonValue* const SidesValue = InData.Find("hit_inset_sides"))
	{
		HitInsetSides = ParseShotSides(*SidesValue);
	}
	bLobbed = DataConverter::GetBool(InData, "lobbed", false);
	BlastRadius = DataConverter::GetFloat(InData, "blast_radius_tiles", 0.0f) * TileSize;
	if (bLobbed)
	{
		Lob.Start(DataConverter::GetFloat(InData, "lob_distance", Range > 0.0f ? Range : TileSize * 6.0f));
		BaseScale = DataConverter::GetFloat(InData, "scale", 1.0f);
	}
}

void Bullet::OnDestroying()
{
	PhysicsObject::OnDestroying();
	if (FlightBody.IsValid())
	{
		GameContext::Get<PhysicsManager>().GetWorld().SetEnabled(FlightBody, false);
	}
}

void Bullet::Update(const float InDelta)
{
	if (!GetVisual())
	{
		return;
	}
	Age += InDelta;
	if (Lifetime > 0.0f && Age >= Lifetime)
	{
		Destroy();
		return;
	}

	const float Radians = GetRotation() * DegreesToRadians;
	const cocos2d::Vec2 CurrentDirection(std::sin(Radians), std::cos(Radians));
	if (bLobbed)
	{
		UpdateLob(InDelta, CurrentDirection);
		return;
	}
	const cocos2d::Vec2 CurrentStart = view::cocos::ToCocos(GetPosition());
	if (!bFiredFromKnown)
	{
		FiredFrom = CurrentStart;
		bFiredFromKnown = true;
	}
	const cocos2d::Vec2 End = CurrentStart + CurrentDirection * (InDelta * MoveSpeed);

	if (MoveSpeed <= 0.0f)
	{
		// A mine lies still, so nothing sweeps into it: look for a vehicle standing on it instead.
		UpdateMine(CurrentDirection);
		return;
	}

	// The bullet is swept along its path as a box, so a fast bullet cannot jump over a thin wall
	// (or through a narrow part of a chipped one) between two frames.
	const auto Self = GetCollisionRect();
	const cocos2d::Vec2 Half(Self.Size.X / 2, Self.Size.Y / 2);

	if (ResolveClashes(CurrentStart, End, Half))
	{
		return;
	}

	GameContext::Get<PhysicsManager>().SyncBodies();

	// The first move starts at the shooter, so a wall touching the tank is met at its surface instead of being skipped from inside.
	const cocos2d::Vec2 FlightStart = bHasOrigin && !bSweptFromOrigin ? Origin : CurrentStart;
	bSweptFromOrigin = true;
	PhysicsManager& Physics = GameContext::Get<PhysicsManager>();
	model::IPhysicsWorld& World = Physics.GetWorld();
	const model::BodyId Flight = EnsureFlightBody(Half);
	World.SetPosition(Flight, model::Vec2f(FlightStart.x, FlightStart.y));
	World.SetVelocity(Flight, model::Vec2f(End.x - FlightStart.x, End.y - FlightStart.y) / InDelta);
	FlightDirection = CurrentDirection;
	World.StepBody(Flight, InDelta);
	const model::Vec2f Reached = World.GetPosition(Flight);
	SetPosition(Reached);
	Physics.Pump();
	if (IsDestroying() || view::cocos::ToCocos(GetPosition()).distance(End) > FlightEpsilon)
	{
		return;
	}

	SetPosition(model::Vec2f(End.x, End.y));
	Travelled += InDelta * MoveSpeed;
	if (!IsInsideBounds(GetCollisionRect()))
	{
		PlayEffect(EdgeEffect, view::cocos::FromCocos(End), view::cocos::FromCocos(CurrentDirection));
		Destroy();
	}
	else if (Range > 0.0f && Travelled >= Range)
	{
		PlayEffect(FadeEffect, view::cocos::FromCocos(End));
		Destroy();
	}
}

void Bullet::UpdateMine(const cocos2d::Vec2& InDirection)
{
	const cocos2d::Vec2 Center = view::cocos::ToCocos(GetPosition());
	const auto Self = GetCollisionRect();
	const cocos2d::Vec2 Half(Self.Size.X / 2, Self.Size.Y / 2);
	PhysicsManager& Physics = GameContext::Get<PhysicsManager>();
	Physics.SyncBodies();
	TArray<model::BodyId> Bodies;
	Physics.GetWorld().SweepAll(model::Vec2f(Center.x, Center.y), model::Vec2f(Center.x, Center.y), model::Vec2f(Half.x, Half.y), [&](const model::BodyId InBody)
		{
		PhysicsObject* const Found = Physics.FindObject(InBody);
		return Found && ObjectCast<Vehicle>(Found) && !Found->IsDestroying() && (Found->GetTeam() != GetTeam() || (bFriendlyFire && Age > MineArmTime)); }, Bodies);
	for (const model::BodyId Body : Bodies)
	{
		if (PhysicsObject* const Victim = Physics.FindObject(Body))
		{
			ImpactPoint = Center;
			FlightDirection = InDirection;
			Hit(Victim, InDirection);
			return;
		}
	}
}

model::BodyId Bullet::EnsureFlightBody(const cocos2d::Vec2& InHalf, const bool bInPassesThrough)
{
	if (FlightBody.IsValid())
	{
		return FlightBody;
	}
	model::BodyDef Definition;
	Definition.Type = model::BodyType::Dynamic;
	Definition.BodyShape.Kind = model::ShapeKind::Box;
	Definition.BodyShape.Size = model::Vec2f(InHalf.x * 2.0f, InHalf.y * 2.0f);
	Definition.BodyShape.Anchor = model::Vec2f(0.5f, 0.5f);
	Definition.Profile.ObjectType = model::CollisionChannel::Projectile;
	Definition.Profile.SetResponseTo(model::CollisionChannel::WorldDynamic, model::CollisionResponse::Ignore);
	Definition.Profile.SetResponseTo(model::CollisionChannel::Projectile, model::CollisionResponse::Ignore);
	if (bInPassesThrough)
	{
		Definition.Profile.SetResponseTo(model::CollisionChannel::WorldStatic, model::CollisionResponse::Ignore);
		Definition.Profile.SetResponseTo(model::CollisionChannel::Pawn, model::CollisionResponse::Ignore);
	}
	Definition.Group = static_cast<unsigned>(GetTeam()) + 1;
	Definition.bHitsOwnGroup = bFriendlyFire;
	Definition.bHasIgnorePoint = true;
	Definition.IgnorePoint = model::Vec2f(FiredFrom.x, FiredFrom.y);
	PhysicsManager& Physics = GameContext::Get<PhysicsManager>();
	FlightBody = Physics.GetWorld().CreateBody(Definition);
	Physics.Listen(FlightBody, this);
	return FlightBody;
}

void Bullet::OnContact(const model::ContactEvent& InEvent)
{
	PhysicsObject* const Target = GameContext::Get<PhysicsManager>().FindObject(InEvent.Hit.Item);
	if (Target && !IsDestroying())
	{
		ImpactPoint = cocos2d::Vec2(InEvent.Hit.ImpactPoint.X, InEvent.Hit.ImpactPoint.Y);
		Hit(Target, FlightDirection);
	}
}

bool Bullet::ResolveClashes(const cocos2d::Vec2& InStart, const cocos2d::Vec2& InEnd, const cocos2d::Vec2& InHalf)
{
	PhysicsManager& Physics = GameContext::Get<PhysicsManager>();
	TArray<model::BodyId> Bodies;
	Physics.GetWorld().SweepAll(model::Vec2f(InStart.x, InStart.y), model::Vec2f(InEnd.x, InEnd.y), model::Vec2f(InHalf.x, InHalf.y), [&](const model::BodyId InBody)
		{
		PhysicsObject* const Found = Physics.FindObject(InBody);
		if (!Found || Found == this || Found->GetType() != EObjectType::Bullet)
		{
			return false;
		}
		const Bullet* const OtherBullet = ObjectCast<Bullet>(Found);
		return !OtherBullet->IsDestroying() && !OtherBullet->bLobbed && OtherBullet->GetTeam() != GetTeam() && (bClash || OtherBullet->bClash) && OtherBullet->GetVisual(); }, Bodies);
	TArray<Bullet*> Met;
	for (const model::BodyId Body : Bodies)
	{
		Met.PushBack(ObjectCast<Bullet>(Physics.FindObject(Body)));
	}
	for (Bullet* const Other : Met)
	{
		const model::ClashResult Result = model::Clash(ClashHealth, Other->ClashHealth);
		ClashHealth = Result.LeftA;
		Other->ClashHealth = Result.LeftB;
		if (Other->ClashHealth <= 0)
		{
			Other->PlayEffect(Other->FadeEffect, Other->GetPosition());
			Other->Destroy();
		}
		if (ClashHealth <= 0)
		{
			PlayEffect(FadeEffect, GetPosition());
			Destroy();
			return true;
		}
	}
	return false;
}

void Bullet::UpdateLob(const float InDelta, const cocos2d::Vec2& InDirection)
{
	const float Before = Lob.GetProgress();
	const bool bLanded = Lob.Advance(InDelta * MoveSpeed);
	const float Moved = (Lob.GetProgress() - Before) * Lob.GetDistance();
	// A lobbed shell flies over everything, so its body ignores all channels and only carries the position.
	model::IPhysicsWorld& World = GameContext::Get<PhysicsManager>().GetWorld();
	const cocos2d::Vec2 Start = view::cocos::ToCocos(GetPosition());
	const model::BodyId Flight = EnsureFlightBody(view::cocos::ToCocos(GetCollisionRect().Size) * 0.5f, true);
	World.SetPosition(Flight, model::Vec2f(Start.x, Start.y));
	World.SetVelocity(Flight, model::Vec2f(InDirection.x, InDirection.y) * (Moved / InDelta));
	World.StepBody(Flight, InDelta);
	const model::Vec2f Reached = World.GetPosition(Flight);
	SetPosition(Reached);
	SetVisualScale(BaseScale * (1.0f + LobScaleGain * Lob.GetHeight()));
	if (bLanded || !IsInsideBounds(GetCollisionRect()))
	{
		Land(InDirection);
	}
}

void Bullet::Land(const cocos2d::Vec2& InDirection)
{
	SetVisualScale(BaseScale);
	const cocos2d::Vec2 Center = view::cocos::ToCocos(GetPosition());
	if (BlastEffect.empty())
	{
		PlayExplosion(view::cocos::FromCocos(Center), true);
	}
	else
	{
		PlayEffect(BlastEffect, view::cocos::FromCocos(Center));
	}
	GameContext::Get<AudioManager>().Play(ids::sounds::HitWall);
	PhysicsManager& Physics = GameContext::Get<PhysicsManager>();
	GameContext::Get<PhysicsManager>().SyncBodies();
	TArray<model::BodyId> Bodies;
	Physics.GetWorld().QueryRadius(model::Vec2f(Center.x, Center.y), BlastRadius, [&](const model::BodyId InBody)
		{
		PhysicsObject* const Found = Physics.FindObject(InBody);
		return Found && ObjectCast<Vehicle>(Found) && !Found->IsDestroying() && Found->GetTeam() != GetTeam(); }, Bodies);
	TArray<Vehicle*> Victims;
	for (const model::BodyId Body : Bodies)
	{
		Victims.PushBack(ObjectCast<Vehicle>(Physics.FindObject(Body)));
	}
	for (Vehicle* Victim : Victims)
	{
		Victim->ApplyDamage(GetDamage(), GetTeam());
	}
	ChipWalls(InDirection);
	Destroy();
}

bool Bullet::ChipWalls(const cocos2d::Vec2& InDirection)
{
	const auto Self = GetCollisionRect();
	const float HalfAlong = std::fabs(InDirection.x) * Self.Size.X / 2 + std::fabs(InDirection.y) * Self.Size.Y / 2;
	const cocos2d::Vec2 Contact = view::cocos::ToCocos(GetPosition()) + InDirection * HalfAlong;
	const cocos2d::Rect Area = BlastArea(Contact, InDirection, ChipWidth, ChipDepth * ChipDepthUnit);
	const model::HitSide Side = SideFacing(InDirection);

	TArray<Wall*> Walls;
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Walls](Wall& InObject)
		{
		if (!InObject.IsDestroying())
		{
			Walls.PushBack(&InObject);
		} });

	int Removed = 0;
	for (Wall* CurrentWall : Walls)
	{
		Removed += CurrentWall->Chip(view::cocos::FromCocos(Area), Side, ChipDepth, ChipDamage, bBreaksStone);
	}
	return Removed > 0;
}

cocos2d::Vec2 Bullet::GetImpactPoint(const cocos2d::Vec2& InDirection) const
{
	const bool bInset = (HitInsetSides & (1 << static_cast<int>(SideFacing(InDirection)))) != 0;
	return bInset ? ImpactPoint + InDirection * HitInset : ImpactPoint;
}

void Bullet::Hit(PhysicsObject* const InTarget, const cocos2d::Vec2& InDirection)
{
	if (bExplodesOnHit)
	{
		if (BlastEffect.empty())
		{
			PlayExplosion(GetPosition(), false);
		}
		else
		{
			PlayEffect(BlastEffect, GetPosition(), view::cocos::FromCocos(InDirection));
		}
	}

	const bool bWall = InTarget->GetType() == EObjectType::Wall;
	if (!bExplodesOnHit && bWall && BouncesLeft > 0)
	{
		PlayEffect(InTarget->GetHitEffect().View(), view::cocos::FromCocos(GetImpactPoint(InDirection)), view::cocos::FromCocos(InDirection));
	}

	const model::ProjectileHitOutcome Outcome = model::ResolveProjectileHit({ bWall ? model::ProjectileTarget::Wall : model::ProjectileTarget::Other, BouncesLeft, GetDamage(), InTarget->GetTeam() == GetTeam(), FriendlyFireShare });
	if (Outcome.Action == model::ProjectileAction::Bounce)
	{
		BouncesLeft = Outcome.BouncesLeft;
		events::Report("bullet.bounced");
		SetRotation(GetRotation() + 180.0f);
		const cocos2d::Vec2 BouncedPosition = view::cocos::ToCocos(GetPosition()) - InDirection * BounceBackOff;
		SetPosition(model::Vec2f(BouncedPosition.x, BouncedPosition.y));
		GameContext::Get<AudioManager>().Play(ids::sounds::HitArmor);
		return;
	}
	if (Outcome.Action == model::ProjectileAction::ChipWall)
	{
		events::Report("bullet.hit_wall");
		const bool bChipped = ChipWalls(InDirection);
		if (!bExplodesOnHit && !bChipped)
		{
			PlayEffect(InTarget->GetHitEffect().View(), view::cocos::FromCocos(GetImpactPoint(InDirection)), view::cocos::FromCocos(InDirection));
		}
		GameContext::Get<AudioManager>().Play(bChipped || InTarget->IsDestroyable() ? ids::sounds::HitWall : ids::sounds::HitArmor);
	}
	else
	{
		// Tanks play their own hit sound (it depends on their armor).
		if (!ObjectCast<Vehicle>(InTarget))
		{
			GameContext::Get<AudioManager>().Play(InTarget->IsDestroyable() ? ids::sounds::HitWall : ids::sounds::HitArmor);
		}
		if (auto TargetTank = ObjectCast<Vehicle>(InTarget))
		{
			events::Report("bullet.hit_tank");
			TargetTank->ApplyDamageFrom(Outcome.Damage, GetTeam(), InDirection);
		}
		else
		{
			InTarget->ApplyDamage(GetDamage(), GetTeam());
		}
		if (!bExplodesOnHit && !InTarget->IsDestroying())
		{
			PlayEffect(InTarget->GetHitEffect().View(), view::cocos::FromCocos(GetImpactPoint(InDirection)), view::cocos::FromCocos(InDirection));
		}
	}
	Destroy();
}

} // namespace game
