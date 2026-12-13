#pragma once

#include <chrono>

#include "templates/TFunction.h"

namespace game::view::cocos
{

/**
 * Calls GameContext::Tick (the model's own update) once per engine scheduler step, before everything else updates.
 * Pause and time scale of the engine therefore move game time the same way, in the game and in tests.
 */
class CocosClockDriver
{
public:
	/** Tests that must replay exactly: the managers' tick has no wall-clock budget, so queued work finishes on the same step every run. */
	static inline bool bUnlimitedBudget = false;
	CocosClockDriver();
	~CocosClockDriver();
	CocosClockDriver(const CocosClockDriver&) = delete;
	CocosClockDriver& operator=(const CocosClockDriver&) = delete;

	void update(float InDelta);

	/**
	 * A level that records or plays back owns the frame: it gets the frame time and the budget and ticks the game
	 * context itself, so it knows exactly what the clock saw. A paused director calls neither.
	 * A new level takes over before the old one leaves, so clearing names who asks.
	 */
	using FrameOwner = TFunction<void(float, std::chrono::microseconds)>;
	void SetFrameOwner(const void* InKey, const FrameOwner& InOwner)
	{
		OwnerKey = InKey;
		Owner = InOwner;
	}
	void ClearFrameOwner(const void* InKey)
	{
		if (OwnerKey == InKey)
		{
			OwnerKey = nullptr;
			Owner = FrameOwner();
		}
	}

private:
	/** Wall-time limit of one GameContext::Tick, from tick_budget_ms of platform/loading.json (read once the config is loaded). */
	std::chrono::microseconds TickBudget{ std::chrono::microseconds::max() };
	bool bBudgetRead{ false };
	const void* OwnerKey{ nullptr };
	FrameOwner Owner;
};

} // namespace game::view::cocos
