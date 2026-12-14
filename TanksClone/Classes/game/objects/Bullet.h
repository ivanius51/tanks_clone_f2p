#pragma once

#include <memory>

#include "game/PhysicsManager.h"
#include "game/objects/PhysicsObject.h"
#include "model/combat/LobFlight.h"

namespace game
{
class Bullet;
using FBulletHandle = THandle<Bullet>;
/**
 * Flies straight ahead (the way its node is rotated) until it hits something solid
 * of another team or leaves the bounds. Hitting walls chips their cells away.
 * TODO: mines (speed 0, never expire) and traps are overlap triggers like Pickup: move them to a shared Trigger object
 * (model::OverlapFilter picks who sets it off, model::OverlapTracker reports enter/exit) and keep Bullet for flying shells.
 */
class Bullet : public PhysicsObject, private IBodyListener
{
public:
	bool IsLobbed() const { return bLobbed; }
	float GetBlastRadius() const { return BlastRadius; }
	/** Where a lobbed shell comes down. */
	model::Vec2f GetLanding() const;
	bool IsMine() const;
	bool Clashes() const { return bClash; }
	~Bullet() override;

	/** Builds the bullet without a view; the factory attaches one. */
	static FBulletHandle Create();

	void Configure(const model::JsonValue::Object& InData) override;
	void Reinit() override;
	model::Vec2f GetVelocity() const;

protected:
	void Update(float InDelta) override;
	void OnDestroying() override;

private:
	DamageSource GetDamageSource() const { return DamageSource(GetTeam(), bAbandoned, OwnerSeat); }
	Bullet() = default;

	bool Build() override;
	void OnContact(const model::ContactEvent& InEvent) override;
	model::BodyId EnsureFlightBody(const model::Vec2f& InHalf, bool bInPassesThrough = false);
	void Hit(PhysicsObject* InTarget, const model::Vec2f& InDirection);
	model::Vec2f GetImpactPoint(const model::Vec2f& InDirection) const;
	/** InReach extends the chipped area ahead of the shot (a near miss at the end of its range still bites the wall it almost reached). */
	bool ChipWalls(const model::Vec2f& InDirection, float InReach = 0.0f);
	void UpdateMine(const model::Vec2f& InDirection);
	void UpdateLob(float InDelta, const model::Vec2f& InDirection);
	bool ResolveClashes(const model::Vec2f& InStart, const model::Vec2f& InEnd, const model::Vec2f& InHalf);
	void Land(const model::Vec2f& InDirection);

	float MoveSpeed{ 500.0f };
	bool bExplodesOnHit{ false };
	float ChipWidth{ 64.0f };
	float ChipDepth{ 2.0f };
	float NearChipReach{ 0.0f };
	int ChipDamage{ 2 };
	bool bBreaksStone{ false };
	float Range{ 0.0f };
	std::string EdgeEffect;
	std::string FadeEffect;
	std::string BlastEffect;
	float Travelled{ 0.0f };
	int BouncesLeft{ 0 };
	float Lifetime{ 0.0f };
	float Age{ 0.0f };
	bool bLobbed{ false };
	bool bFriendlyFire{ false };
	/** Fired by the tank of a player who left. */
	bool bAbandoned{ false };
	/** The seat of the player who fired; -1 for everybody else. */
	std::int8_t OwnerSeat{ -1 };
	float FriendlyFireShare{ 1.0f };
	bool bClash{ false };
	int ClashHealth{ 1 };
	model::Vec2f FiredFrom;
	bool bFiredFromKnown{ false };
	model::BodyId FlightBody;
	bool bSweptFromOrigin{ false };
	bool bHasOrigin{ false };
	model::Vec2f Origin;
	model::Vec2f FlightDirection;
	model::Vec2f ImpactPoint;
	float HitInset{ 0.0f };
	int HitInsetSides{ 0 };
	float BlastRadius{ 0.0f };
	float BaseScale{ 1.0f };
	model::LobFlight Lob;
};
} // namespace game
