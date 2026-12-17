#pragma once

#include <memory>
#include <string>

#include "game/objects/PhysicsObject.h"
#include "model/combat/PickupLifetime.h"
#include "model/physics/OverlapFilter.h"
#include "model/physics/OverlapTracker.h"
#include "templates/TFunction.h"

namespace game
{
class Pickup;
class Vehicle;
using FPickupHandle = THandle<Pickup>;

/** An item lying on the map. Whoever its filter accepts (by default the player's vehicle) collects it by driving over it. */
class Pickup : public PhysicsObject
{
public:
	/** Builds the pickup without a view; the factory attaches one. */
	static FPickupHandle Create();

	void Configure(const model::JsonValue::Object& InData) override;
	/** Told the coins and the collector's seat (-1 for nobody's). */
	void SetOnCoins(const TFunction<void(int, int)>& InOnCoins);
	void SetOnPicked(const TFunction<void()>& InOnPicked);
	EBonusType GetBonusKind() const { return BonusKind; }
	/** Seconds until it vanishes; a large number when it never does. */
	float GetSecondsLeft() const { return Life.GetSecondsLeft(); }
	static constexpr float NeverVanishes = model::PickupLifetime::NeverVanishes;

protected:
	void Update(float InDelta) override;

private:
	Pickup() = default;

	bool Build() override;

	void Collect(Vehicle& InCollector);

	model::OverlapFilter CollectedBy;
	model::OverlapTracker Overlaps;
	EBonusType BonusKind{ EBonusType::Undefined };
	int Amount{ 1 };
	std::string BuffId;
	std::string PickupEffect;
	model::PickupLifetime Life;
	TFunction<void(int, int)> OnCoins;
	TFunction<void()> OnPicked;
};
} // namespace game
