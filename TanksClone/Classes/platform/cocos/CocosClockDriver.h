#pragma once

#include <chrono>

#include "model/base/FixedStep.h"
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

	/** Recording and playback: frame time is cut into equal steps; each advances the model clock, then runs InStep. */
	void SetLockstep(float InStepSeconds, const TFunction<void(float)>& InStep);
	void ClearLockstep();

private:
	/** Wall-time limit of one GameContext::Tick, from tick_budget_ms of resources.json (read once the config is loaded). */
	std::chrono::microseconds TickBudget = std::chrono::microseconds::max();
	bool bBudgetRead = false;
	model::FixedStep Stepper;
	TFunction<void(float)> Step;
};

} // namespace game::view::cocos
