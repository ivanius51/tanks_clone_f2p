#pragma once

#include <cstddef>

#include "model/component/Component.h"
#include "templates/TContainers.h"

namespace game::model
{
/** The timing of one gun: how it overheats and how many shells a trigger pull sends. */
struct WeaponTiming
{
	int HeatShots{ 0 };
	float CoolTime{ 0.0f };
	float CoolDelay{ 0.3f };
	int BurstCount{ 1 };
	float BurstInterval{ 0.0f };
};

/**
 * The state of a tank's guns: which one is out, how long each still reloads, how hot each is, the burst that is
 * being fired, and the trigger. The owner keeps the gun definitions in the same order and does the shooting; the rack copies each gun's timing when it is added, so a later change to a definition's timing needs a new Add.
 */
class WeaponRack final : public IComponent
{
public:
	/** Forgets all guns and the burst; the trigger is left as it is. */
	void Clear();
	void Add(const WeaponTiming& InTiming);

	std::size_t GetCount() const { return Slots.Size(); }
	std::size_t GetActive() const { return Active; }
	bool Select(std::size_t InIndex);
	/** The next gun, wrapping around; false when there is only one. */
	bool SelectNext();

	float GetReloadRemaining() const;
	bool IsReloading() const { return GetReloadRemaining() > 0.0f; }

	/** The active gun fired: it reloads (or cools down when it overheated) and a burst may follow. */
	void OnFired(float InReloadTime);
	/** Reload timers run down and hot guns cool. */
	void Tick(float InDelta) override;

	/** Runs the burst clock; true when the next shell of the burst is due now (fire it, then call BurstFired). */
	bool IsBurstDue(float InDelta, bool bInTurning, bool bInCanShoot);
	std::size_t GetBurstGun() const { return BurstGun; }
	void BurstFired();

	void QueueShot() { bShotQueued = true; }
	/** True once if a shot was waiting for the turn to end. */
	bool TakeQueuedShot();
	bool IsShotQueued() const { return bShotQueued; }
	void SetTriggerHeld(const bool bInHeld) { bTriggerHeld = bInHeld; }
	bool IsTriggerHeld() const { return bTriggerHeld; }

private:
	struct Slot
	{
		WeaponTiming Timing;
		float Reload{ 0.0f };
		float Heat{ 0.0f };
		float SinceShot{ 0.0f };
	};

	TArray<Slot> Slots;
	std::size_t Active{ 0 };
	int BurstLeft{ 0 };
	float BurstTimer{ 0.0f };
	std::size_t BurstGun{ 0 };
	bool bShotQueued{ false };
	bool bTriggerHeld{ false };
};
} // namespace game::model
