#include "platform/cocos/CocosClockDriver.h"

#include "cocos2d.h"

#include <algorithm>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/control/CommandsManager.h"
#include "model/base/Scheduler.h"
#include "model/base/SimulationClock.h"
#include "services/ResourceManager.h"

namespace game::view::cocos
{

CocosClockDriver::CocosClockDriver()
{
	cocos2d::Director::getInstance()->getScheduler()->scheduleUpdate(this, cocos2d::Scheduler::PRIORITY_SYSTEM, false);
}

CocosClockDriver::~CocosClockDriver()
{
	cocos2d::Director::getInstance()->getScheduler()->unscheduleUpdate(this);
}

void CocosClockDriver::update(const float InDelta)
{
	if (!bBudgetRead && GameContext::Get<ResourceManager>().IsTableLoaded())
	{
		const float BudgetMilliseconds = ConfigReader::GetResourcesConfig().GetValueOr("tick_budget_ms", 12.0f);
		TickBudget = std::chrono::microseconds(static_cast<long long>(std::max(0.5f, BudgetMilliseconds) * 1000.0f));
		bBudgetRead = true;
	}
	const std::chrono::microseconds Budget = bUnlimitedBudget ? std::chrono::microseconds::max() : TickBudget;
	CommandsManager& Commands = GameContext::Get<CommandsManager>();
	if (!Step)
	{
		GameContext::Get().Tick(InDelta * 1000.0f, Budget);
		Commands.ForceSend();
		return;
	}
	for (int Left = Stepper.Advance(InDelta); Left > 0 && Step; --Left)
	{
		// Gameplay timers must fire on the same step every run, so only they ignore the frame budget.
		GameContext::Get().Tick(Stepper.GetSeconds() * 1000.0f, Budget, true);
		Step(Stepper.GetSeconds());
	}
}

void CocosClockDriver::SetLockstep(const float InStepSeconds, const TFunction<void(float)>& InStep)
{
	Stepper = model::FixedStep(InStepSeconds);
	Step = InStep;
}

void CocosClockDriver::ClearLockstep()
{
	Step = TFunction<void(float)>();
}

} // namespace game::view::cocos
