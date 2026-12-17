#include "game/objects/Bullet.h"

#include <algorithm>
#include <cmath>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/EventReport.h"
#include "model/combat/BulletClash.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "services/AudioManager.h"
#include "templates/TContainers.h"

namespace game
{

namespace
{
	constexpr float DegreesToRadians{ 3.14159265358979323846f / 180.0f };
	// Depth of the blast is counted in quarter tiles; the wall decides what one of its cells is.
	constexpr float ChipDepthUnit{ TileSize / 4.0f };
	// The blast starts this far behind the contact point, so the face the bullet touched is inside it.
	constexpr float ContactSlack{ 1.0f };
	// A bounced bullet steps off the wall so its next sweep does not start inside it.
	constexpr float BounceBackOff{ 2.0f };
	// A lobbed shell looks this much bigger at the top of its arc.
	constexpr float LobScaleGain{ 0.8f };

	constexpr float DefaultHitInsetTiles{ 1.0f / 16.0f };
	constexpr int DefaultHitInsetSides{ 1 << static_cast<int>(model::HitSide::Bottom) };

	int ParseShotSides(const model::JsonValue& InList)
	{
		int Mask{ 0 };
		for (const model::JsonValue& Item : InList.GetArray())
		{
			const std::string Name{ Item.AsString() };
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

	model::HitSide SideFacing(const model::Vec2f& InDirection)
	{
		if (std::fabs(InDirection.Y) > std::fabs(InDirection.X))
		{
			return InDirection.Y > 0.0f ? model::HitSide::Bottom : model::HitSide::Top;
		}
		return InDirection.X > 0.0f ? model::HitSide::Left : model::HitSide::Right;
	}

	constexpr float FlightEpsilon{ 0.01f };
	constexpr float MineArmTime{ 1.0f }; // seconds before a mine can hurt its own side (the layer drives off it)

	model::RectF BlastArea(const model::Vec2f& InContact, const model::Vec2f& InDirection, const float InWidth, const float InDepth)
	{
		const model::Vec2f CurrentStart{ InContact - InDirection * ContactSlack };
		const model::Vec2f End{ InContact + InDirection * InDepth };
		const model::Vec2f Across(std::fabs(InDirection.Y), std::fabs(InDirection.X));
		const model::Vec2f Low(std::min(CurrentStart.X, End.X), std::min(CurrentStart.Y, End.Y));
		const model::Vec2f High(std::max(CurrentStart.X, End.X), std::max(CurrentStart.Y, End.Y));
		const model::Vec2f Grow{ Across * (InWidth / 2) };
		return model::RectF(Low.X - Grow.X, Low.Y - Grow.Y, High.X - Low.X + 2 * Grow.X, High.Y - Low.Y + 2 * Grow.Y);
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
	const bool bResult{ PhysicsObject::Build() };
	SetType(EObjectType::Bullet);
	SetPassable(true); // bullets never block vehicles
	StartUpdating();
	return bResult;
}

model::Vec2f Bullet::GetVelocity() const
{
	if (bLobbed || !IsInWorld())
	{
		return model::Vec2f();
	}
	const float Radians{ GetRotation() * DegreesToRadians };
	return model::Vec2f(std::sin(Radians), std::cos(Radians)) * MoveSpeed;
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
	bAbandoned = false;
	OwnerSeat = -1;
	MoveSpeed = 500.0f;
	bExplodesOnHit = false;
	ChipWidth = 64.0f;
	ChipDepth = 2.0f;
	NearChipReach = 0.0f;
	ChipDamage = 2;
	bBreaksStone = false;
	EdgeEffect.clear();
	FadeEffect.clear();
	BlastEffect.clear();
	Shell.Reset();
	bLobbed = false;
	bFriendlyFire = false;
	FriendlyFireShare = 1.0f;
	bClash = false;
	FiredFrom = model::Vec2f();
	bFiredFromKnown = false;
	bSweptFromOrigin = false;
	bHasOrigin = false;
	Origin = model::Vec2f();
	FlightDirection = model::Vec2f();
	ImpactPoint = model::Vec2f();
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
	bAbandoned = DataConverter::GetBool(InData, "abandoned", false);
	OwnerSeat = static_cast<std::int8_t>(DataConverter::GetInt(InData, "owner_seat", -1));
	FriendlyFireShare = DataConverter::GetFloat(InData, "friendly_fire_share", FriendlyFireShare);
	bClash = DataConverter::GetBool(InData, "bullet_clash", bClash);
	Shell.SetClashHealth(DataConverter::GetInt(InData, "bullet_health", Shell.GetClashHealth()));
	ChipWidth = DataConverter::GetFloat(InData, "chip_width", ChipWidth);
	ChipDepth = DataConverter::GetFloat(InData, "chip_depth", ChipDepth);
	NearChipReach = DataConverter::GetFloat(InData, "near_chip_tiles", 0.0f) * TileSize;
	ChipDamage = DataConverter::GetInt(InData, "chip_damage", ChipDamage);
	bBreaksStone = DataConverter::GetBool(InData, "breaks_stone", bBreaksStone);
	Shell.SetRange(DataConverter::GetFloat(InData, "range_tiles", 0.0f) * TileSize);
	EdgeEffect = DataConverter::GetString(InData, "edge_effect", EdgeEffect);
	FadeEffect = DataConverter::GetString(InData, "fade_effect", FadeEffect);
	BlastEffect = DataConverter::GetString(InData, "blast_effect", BlastEffect);
	Shell.SetBouncesLeft(DataConverter::GetInt(InData, "bounces", 0));
	Shell.SetLifetime(DataConverter::GetFloat(InData, "lifetime", 0.0f));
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
		Lob.Start(DataConverter::GetFloat(InData, "lob_distance", Shell.GetRange() > 0.0f ? Shell.GetRange() : TileSize * 6.0f));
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
	if (!IsInWorld())
	{
		return;
	}
	if (Shell.AdvanceAge(InDelta))
	{
		Destroy();
		return;
	}

	const float Radians{ GetRotation() * DegreesToRadians };
	const model::Vec2f CurrentDirection(std::sin(Radians), std::cos(Radians));
	if (bLobbed)
	{
		UpdateLob(InDelta, CurrentDirection);
		return;
	}
	const model::Vec2f CurrentStart{ GetPosition() };
	if (!bFiredFromKnown)
	{
		FiredFrom = CurrentStart;
		bFiredFromKnown = true;
	}
	const model::Vec2f End{ CurrentStart + CurrentDirection * (InDelta * MoveSpeed) };

	if (MoveSpeed <= 0.0f)
	{
		// A mine lies still, so nothing sweeps into it: look for a vehicle standing on it instead.
		UpdateMine(CurrentDirection);
		return;
	}

	// The bullet is swept along its path as a box, so a fast bullet cannot jump over a thin wall
	// (or through a narrow part of a chipped one) between two frames.
	const auto Self{ GetCollisionRect() };
	const model::Vec2f Half(Self.Size.X / 2, Self.Size.Y / 2);

	if (ResolveClashes(CurrentStart, End, Half))
	{
		return;
	}

	GameContext::Get<PhysicsManager>().SyncBodies();

	// The first move starts at the shooter, so a wall touching the tank is met at its surface instead of being skipped from inside.
	const model::Vec2f FlightStart{ bHasOrigin && !bSweptFromOrigin ? Origin : CurrentStart };
	bSweptFromOrigin = true;
	PhysicsManager& Physics{ GameContext::Get<PhysicsManager>() };
	model::IPhysicsWorld& World{ Physics.GetWorld() };
	const model::BodyId Flight{ EnsureFlightBody(Half) };
	World.SetPosition(Flight, model::Vec2f(FlightStart.X, FlightStart.Y));
	World.SetVelocity(Flight, model::Vec2f(End.X - FlightStart.X, End.Y - FlightStart.Y) / InDelta);
	FlightDirection = CurrentDirection;
	World.StepBody(Flight, InDelta);
	const model::Vec2f Reached{ World.GetPosition(Flight) };
	SetPosition(Reached);
	Physics.Pump();
	if (IsDestroying() || GetPosition().DistanceTo(End) > FlightEpsilon)
	{
		return;
	}

	SetPosition(model::Vec2f(End.X, End.Y));
	Shell.AddTravel(InDelta * MoveSpeed);
	if (!IsInsideBounds(GetCollisionRect()))
	{
		PlayEffect(EdgeEffect, End, CurrentDirection);
		Destroy();
	}
	else if (Shell.IsRangeReached())
	{
		if (NearChipReach > 0.0f && ChipWalls(CurrentDirection, NearChipReach))
		{
			events::Report("bullet.near_chip");
		}
		PlayEffect(FadeEffect, End, CurrentDirection);
		Destroy();
	}
}

void Bullet::UpdateMine(const model::Vec2f& InDirection)
{
	const model::Vec2f Center{ GetPosition() };
	const auto Self{ GetCollisionRect() };
	const model::Vec2f Half(Self.Size.X / 2, Self.Size.Y / 2);
	PhysicsManager& Physics{ GameContext::Get<PhysicsManager>() };
	Physics.SyncBodies();
	TArray<model::BodyId> Bodies;
	Physics.GetWorld().SweepAll(model::Vec2f(Center.X, Center.Y), model::Vec2f(Center.X, Center.Y), model::Vec2f(Half.X, Half.Y), [&](const model::BodyId InBody)
		{
		PhysicsObject* const Found = Physics.FindObject(InBody);
		return Found && ObjectCast<Vehicle>(Found) && !Found->IsDestroying() && (Found->GetTeam() != GetTeam() || (bFriendlyFire && Shell.GetAge() > MineArmTime)); }, Bodies);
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

model::BodyId Bullet::EnsureFlightBody(const model::Vec2f& InHalf, const bool bInPassesThrough)
{
	if (FlightBody.IsValid())
	{
		return FlightBody;
	}
	model::BodyDef Definition;
	Definition.Type = model::BodyType::Dynamic;
	Definition.BodyShape.Kind = model::ShapeKind::Box;
	Definition.BodyShape.Size = model::Vec2f(InHalf.X * 2.0f, InHalf.Y * 2.0f);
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
	Definition.IgnorePoint = model::Vec2f(FiredFrom.X, FiredFrom.Y);
	PhysicsManager& Physics{ GameContext::Get<PhysicsManager>() };
	FlightBody = Physics.GetWorld().CreateBody(Definition);
	Physics.Listen(FlightBody, this);
	return FlightBody;
}

void Bullet::OnContact(const model::ContactEvent& InEvent)
{
	PhysicsObject* const Target = GameContext::Get<PhysicsManager>().FindObject(InEvent.Hit.Item);
	if (Target && !IsDestroying())
	{
		ImpactPoint = model::Vec2f(InEvent.Hit.ImpactPoint.X, InEvent.Hit.ImpactPoint.Y);
		Hit(Target, FlightDirection);
	}
}

bool Bullet::ResolveClashes(const model::Vec2f& InStart, const model::Vec2f& InEnd, const model::Vec2f& InHalf)
{
	PhysicsManager& Physics{ GameContext::Get<PhysicsManager>() };
	TArray<model::BodyId> Bodies;
	Physics.GetWorld().SweepAll(model::Vec2f(InStart.X, InStart.Y), model::Vec2f(InEnd.X, InEnd.Y), model::Vec2f(InHalf.X, InHalf.Y), [&](const model::BodyId InBody)
		{
		PhysicsObject* const Found = Physics.FindObject(InBody);
		if (!Found || Found == this || Found->GetType() != EObjectType::Bullet)
		{
			return false;
		}
		const Bullet* const OtherBullet = ObjectCast<Bullet>(Found);
		return !OtherBullet->IsDestroying() && !OtherBullet->bLobbed && OtherBullet->GetTeam() != GetTeam() && (bClash || OtherBullet->bClash) && OtherBullet->IsInWorld(); }, Bodies);
	TArray<Bullet*> Met;
	for (const model::BodyId Body : Bodies)
	{
		Met.PushBack(ObjectCast<Bullet>(Physics.FindObject(Body)));
	}
	for (Bullet* const Other : Met)
	{
		const model::ClashResult Result{ model::Clash(Shell.GetClashHealth(), Other->Shell.GetClashHealth()) };
		Shell.SetClashHealth(Result.LeftA);
		Other->Shell.SetClashHealth(Result.LeftB);
		if (Other->Shell.GetClashHealth() <= 0)
		{
			Other->PlayEffect(Other->FadeEffect, Other->GetPosition());
			Other->Destroy();
		}
		if (Shell.GetClashHealth() <= 0)
		{
			PlayEffect(FadeEffect, GetPosition());
			Destroy();
			return true;
		}
	}
	return false;
}

model::Vec2f Bullet::GetLanding() const
{
	const float Radians{ GetRotation() * DegreesToRadians };
	const float Left{ Lob.GetDistance() * (1.0f - Lob.GetProgress()) };
	return GetPosition() + model::Vec2f(std::sin(Radians), std::cos(Radians)) * Left;
}

bool Bullet::IsMine() const
{
	return !bLobbed && MoveSpeed <= 0.0f;
}

void Bullet::UpdateLob(const float InDelta, const model::Vec2f& InDirection)
{
	const float Before{ Lob.GetProgress() };
	const bool bLanded{ Lob.Advance(InDelta * MoveSpeed) };
	const float Moved{ (Lob.GetProgress() - Before) * Lob.GetDistance() };
	// A lobbed shell flies over everything, so its body ignores all channels and only carries the position.
	model::IPhysicsWorld& World{ GameContext::Get<PhysicsManager>().GetWorld() };
	const model::Vec2f Start{ GetPosition() };
	const model::BodyId Flight{ EnsureFlightBody(GetCollisionRect().Size * 0.5f, true) };
	World.SetPosition(Flight, model::Vec2f(Start.X, Start.Y));
	World.SetVelocity(Flight, model::Vec2f(InDirection.X, InDirection.Y) * (Moved / InDelta));
	World.StepBody(Flight, InDelta);
	const model::Vec2f Reached{ World.GetPosition(Flight) };
	SetPosition(Reached);
	SetVisualScale(BaseScale * (1.0f + LobScaleGain * Lob.GetHeight()));
	if (bLanded || !IsInsideBounds(GetCollisionRect()))
	{
		Land(InDirection);
	}
}

void Bullet::Land(const model::Vec2f& InDirection)
{
	SetVisualScale(BaseScale);
	const model::Vec2f Center{ GetPosition() };
	if (BlastEffect.empty())
	{
		PlayExplosion(Center, true);
	}
	else
	{
		PlayEffect(BlastEffect, Center);
	}
	GameContext::Get<AudioManager>().Play(ids::sounds::HitWall);
	PhysicsManager& Physics{ GameContext::Get<PhysicsManager>() };
	GameContext::Get<PhysicsManager>().SyncBodies();
	TArray<model::BodyId> Bodies;
	Physics.GetWorld().QueryRadius(model::Vec2f(Center.X, Center.Y), BlastRadius, [&](const model::BodyId InBody)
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
		Victim->ApplyDamage(GetDamage(), GetDamageSource());
	}
	ChipWalls(InDirection);
	Destroy();
}

bool Bullet::ChipWalls(const model::Vec2f& InDirection, const float InReach)
{
	const auto Self{ GetCollisionRect() };
	const float HalfAlong{ std::fabs(InDirection.X) * Self.Size.X / 2 + std::fabs(InDirection.Y) * Self.Size.Y / 2 };
	const model::Vec2f Contact{ GetPosition() + InDirection * HalfAlong };
	const model::RectF Area{ BlastArea(Contact, InDirection, ChipWidth, ChipDepth * ChipDepthUnit + InReach) };
	const model::HitSide Side{ SideFacing(InDirection) };

	TArray<Wall*> Walls;
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Walls](Wall& InObject)
		{
		if (!InObject.IsDestroying())
		{
			Walls.PushBack(&InObject);
		} });

	int Removed{ 0 };
	for (Wall* CurrentWall : Walls)
	{
		Removed += CurrentWall->Chip(Area, Side, ChipDepth, ChipDamage, bBreaksStone, GetDamage(), GetDamageSource());
	}
	return Removed > 0;
}

model::Vec2f Bullet::GetImpactPoint(const model::Vec2f& InDirection) const
{
	const bool bInset{ (HitInsetSides & (1 << static_cast<int>(SideFacing(InDirection)))) != 0 };
	return bInset ? ImpactPoint + InDirection * HitInset : ImpactPoint;
}

void Bullet::Hit(PhysicsObject* const InTarget, const model::Vec2f& InDirection)
{
	if (bExplodesOnHit)
	{
		if (BlastEffect.empty())
		{
			PlayExplosion(GetPosition(), false);
		}
		else
		{
			PlayEffect(BlastEffect, GetPosition(), InDirection);
		}
	}

	const bool bWall{ InTarget->GetType() == EObjectType::Wall };
	if (!bExplodesOnHit && bWall && Shell.GetBouncesLeft() > 0)
	{
		PlayEffect(InTarget->GetHitEffect().View(), GetImpactPoint(InDirection), InDirection);
	}

	const model::ProjectileHitOutcome Outcome{ model::ResolveProjectileHit({ bWall ? model::ProjectileTarget::Wall : model::ProjectileTarget::Other, Shell.GetBouncesLeft(), GetDamage(), InTarget->GetTeam() == GetTeam(), FriendlyFireShare }) };
	if (Outcome.Action == model::ProjectileAction::Bounce)
	{
		Shell.SetBouncesLeft(Outcome.BouncesLeft);
		events::Report("bullet.bounced");
		SetRotation(GetRotation() + 180.0f);
		const model::Vec2f BouncedPosition{ GetPosition() - InDirection * BounceBackOff };
		SetPosition(model::Vec2f(BouncedPosition.X, BouncedPosition.Y));
		GameContext::Get<AudioManager>().Play(ids::sounds::HitArmor);
		return;
	}
	if (Outcome.Action == model::ProjectileAction::ChipWall)
	{
		events::Report("bullet.hit_wall");
		const bool bChipped{ ChipWalls(InDirection) };
		if (!bExplodesOnHit && !bChipped)
		{
			PlayEffect(InTarget->GetHitEffect().View(), GetImpactPoint(InDirection), InDirection);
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
			TargetTank->ApplyDamageFrom(Outcome.Damage, GetDamageSource(), InDirection);
		}
		else
		{
			InTarget->ApplyDamage(GetDamage(), GetDamageSource());
		}
		if (!bExplodesOnHit && !InTarget->IsDestroying())
		{
			PlayEffect(InTarget->GetHitEffect().View(), GetImpactPoint(InDirection), InDirection);
		}
	}
	Destroy();
}

} // namespace game
