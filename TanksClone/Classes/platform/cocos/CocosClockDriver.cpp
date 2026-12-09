#include "platform/cocos/CocosClockDriver.h"

#include "cocos2d.h"

#include <algorithm>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/control/CommandsManager.h"
#include "model/base/Scheduler.h"
#include "model/base/SimulationClock.h"
#include "services/MusicManager.h"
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
	// Music fades by the engine's frames, not by game time: a replay that owns the frame still hears it.
	GameContext::Get<MusicManager>().Update(InDelta);
	// EXP GameContext::Get<ResourceManager>().Pump();
	const std::chrono::microseconds Budget = bUnlimitedBudget ? std::chrono::microseconds::max() : TickBudget;
	if (Owner)
	{
		Owner(InDelta, Budget);
		return;
	}
	GameContext::Get().Tick(InDelta * 1000.0f, Budget);
	GameContext::Get<CommandsManager>().ForceSend();
}

} // namespace game::view::cocos
