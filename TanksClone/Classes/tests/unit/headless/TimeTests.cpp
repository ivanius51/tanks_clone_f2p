#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/TimeTests.h"

#include <chrono>

#include "model/base/EventTimer.h"
#include "model/base/Scheduler.h"
#include "model/base/SimulationClock.h"
#include "model/base/TimerManager.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
void AddTimeTests(TestSuite& InSuite)
{
	const auto Unlimited = std::chrono::microseconds::max();

	InSuite.Add("SimulationClock: the time scale changes gameplay and UI time, a skip changes only gameplay time", [Unlimited](TestContext& InContext)
		{
			model::SimulationClock Clock;
			Clock.Tick(1000.0f, Unlimited);
			InContext.ExpectNear(static_cast<float>(Clock.GetNow()), 1.0f, 0.0001f, "one second at scale 1");
			Clock.SetTimeScale(0.5f);
			Clock.Tick(1000.0f, Unlimited);
			InContext.ExpectNear(static_cast<float>(Clock.GetNow()), 1.5f, 0.0001f, "half a second at scale 0.5");
			InContext.ExpectNear(static_cast<float>(Clock.GetUiSeconds()), 1.5f, 0.0001f, "the UI time is scaled too");
			Clock.SkipGameplay(10.0);
			InContext.ExpectNear(static_cast<float>(Clock.GetNow()), 11.5f, 0.0001f, "a skip moves the gameplay time");
			InContext.ExpectNear(static_cast<float>(Clock.GetUiSeconds()), 1.5f, 0.0001f, "a skip leaves the UI time alone");
			Clock.SetTimeScale(0.0f);
			Clock.Tick(1000.0f, Unlimited);
			InContext.ExpectNear(static_cast<float>(Clock.GetNow()), 11.5f, 0.0001f, "scale 0 stops the time");
		});

	InSuite.Add("Scheduler: gameplay events follow the clock, a skip fires them, they can be postponed", [Unlimited](TestContext& InContext)
		{
			model::SimulationClock Clock;
			model::Scheduler Events;
			Events.SetClock(&Clock);
			int Fired = 0;
			const auto Early = Events.After(1.0f, [&Fired]() { Fired += 1; });
			const auto Late = Events.After(5.0f, [&Fired]() { Fired += 10; });
			Clock.Tick(500.0f, Unlimited);
			Events.Tick(500.0f, Unlimited);
			InContext.ExpectEqual(Fired, 0, "nothing is due after half a second");
			InContext.Expect(Events.Postpone(Early, 1.0f), "a pending event is postponed");
			Clock.Tick(600.0f, Unlimited);
			Events.Tick(600.0f, Unlimited);
			InContext.ExpectEqual(Fired, 0, "the postponed event waits");
			Clock.SkipGameplay(1.0);
			Events.Tick(0.0f, Unlimited);
			InContext.ExpectEqual(Fired, 1, "a skip makes the postponed event due");
			InContext.Expect(Events.Reschedule(Late, Clock.GetNow() + 100.0), "reschedule moves an event");
			Clock.SkipGameplay(50.0);
			Events.Tick(0.0f, Unlimited);
			InContext.ExpectEqual(Fired, 1, "the rescheduled event is not due yet");
			Clock.SkipGameplay(60.0);
			Events.Tick(0.0f, Unlimited);
			InContext.ExpectEqual(Fired, 11, "and fires after the new time");
			InContext.Expect(!Events.Postpone(Late, 1.0f), "a finished event cannot be postponed");
		});

	InSuite.Add("TimerManager: UI timers follow the time scale and ignore gameplay skips", [Unlimited](TestContext& InContext)
		{
			model::SimulationClock Clock;
			model::TimerManager Timers;
			Timers.SetClock(&Clock);
			int Fired = 0;
			Timers.After(2.0f, [&Fired]() { ++Fired; });
			Clock.SetTimeScale(0.5f);
			Clock.SkipGameplay(100.0);
			Timers.Tick(2000.0f, Unlimited);
			InContext.ExpectEqual(Fired, 0, "two real seconds at scale 0.5 is one UI second");
			Timers.Tick(2000.0f, Unlimited);
			InContext.ExpectEqual(Fired, 1, "and the timer fires after four");
		});

	InSuite.Add("EventTimer: timestamps, remaining time, and postponing only when flexible", [](TestContext& InContext)
		{
			model::EventTimer Stun;
			Stun.Start(10.0, 3.0f);
			InContext.Expect(Stun.IsActive(11.0), "active inside the duration");
			InContext.ExpectNear(Stun.GetRemaining(11.0), 2.0f, 0.0001f, "remaining time");
			InContext.ExpectNear(Stun.GetProgress(11.5), 0.5f, 0.0001f, "progress");
			InContext.Expect(Stun.Postpone(2.0f), "a flexible timer is postponed");
			InContext.Expect(Stun.IsActive(14.0) && Stun.IsFinished(15.0), "the finish moved by two seconds");
			InContext.Expect(Stun.SetDuration(1.0f) && Stun.IsFinished(11.0), "a new duration counts from the start");

			model::EventTimer Fixed(model::EventTimer::EFlex::Fixed);
			Fixed.Start(0.0, 4.0f);
			InContext.Expect(!Fixed.Postpone(1.0f) && !Fixed.SetDuration(1.0f), "a fixed timer refuses changes");
			InContext.ExpectNear(Fixed.GetRemaining(1.0), 3.0f, 0.0001f, "and keeps its finish time");
		});
}
} // namespace game::tests
