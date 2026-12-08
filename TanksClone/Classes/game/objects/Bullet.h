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
	~Bullet() override;

	/** Builds the bullet without a view; the factory attaches one. */
	static FBulletHandle Create();

	void Configure(const model::JsonValue::Object& InData) override;
	void Reinit() override;
	cocos2d::Vec2 GetVelocity() const;

protected:
	void Update(float InDelta) override;
	void OnDestroying() override;

private:
	Bullet() = default;

	bool Build() override;
	void OnContact(const model::ContactEvent& InEvent) override;
	model::BodyId EnsureFlightBody(const cocos2d::Vec2& InHalf, bool bInPassesThrough = false);
	void Hit(PhysicsObject* InTarget, const cocos2d::Vec2& InDirection);
	cocos2d::Vec2 GetImpactPoint(const cocos2d::Vec2& InDirection) const;
	bool ChipWalls(const cocos2d::Vec2& InDirection);
	void UpdateMine(const cocos2d::Vec2& InDirection);
	void UpdateLob(float InDelta, const cocos2d::Vec2& InDirection);
	bool ResolveClashes(const cocos2d::Vec2& InStart, const cocos2d::Vec2& InEnd, const cocos2d::Vec2& InHalf);
	void Land(const cocos2d::Vec2& InDirection);

	float MoveSpeed = 500.0f;
	bool bExplodesOnHit = false;
	float ChipWidth = 64.0f;
	float ChipDepth = 2.0f;
	int ChipDamage = 2;
	bool bBreaksStone = false;
	float Range = 0.0f;
	std::string EdgeEffect;
	std::string FadeEffect;
	std::string BlastEffect;
	float Travelled = 0.0f;
	int BouncesLeft = 0;
	float Lifetime = 0.0f;
	float Age = 0.0f;
	bool bLobbed = false;
	bool bFriendlyFire = false;
	float FriendlyFireShare = 1.0f;
	bool bClash = false;
	int ClashHealth = 1;
	cocos2d::Vec2 FiredFrom;
	bool bFiredFromKnown = false;
	model::BodyId FlightBody;
	bool bSweptFromOrigin = false;
	bool bHasOrigin = false;
	cocos2d::Vec2 Origin;
	cocos2d::Vec2 FlightDirection;
	cocos2d::Vec2 ImpactPoint;
	float HitInset = 0.0f;
	int HitInsetSides = 0;
	float BlastRadius = 0.0f;
	float BaseScale = 1.0f;
	model::LobFlight Lob;
};
} // namespace game
