#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/OverlapTests.h"

#include "model/physics/OverlapFilter.h"
#include "model/physics/OverlapTracker.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
void AddOverlapTests(TestSuite& InSuite)
{
	InSuite.Add("OverlapFilter: types and teams narrow who triggers, empty sets accept anyone", [](TestContext& InContext)
		{
			model::OverlapFilter Anyone;
			InContext.Expect(Anyone.Accepts(EObjectType::Bullet, ETeam::Enemy), "an empty filter accepts anything");

			model::OverlapFilter PlayerVehicles;
			PlayerVehicles.AllowType(EObjectType::Vehicle).AllowTeam(ETeam::Player);
			InContext.Expect(PlayerVehicles.Accepts(EObjectType::Vehicle, ETeam::Player), "the player's vehicle triggers");
			InContext.Expect(!PlayerVehicles.Accepts(EObjectType::Vehicle, ETeam::Enemy), "an enemy vehicle does not");
			InContext.Expect(!PlayerVehicles.Accepts(EObjectType::Bullet, ETeam::Player), "a bullet does not");

			model::OverlapFilter AnyVehicle;
			AnyVehicle.AllowType(EObjectType::Vehicle);
			InContext.Expect(AnyVehicle.Accepts(EObjectType::Vehicle, ETeam::Enemy) && AnyVehicle.Accepts(EObjectType::Vehicle, ETeam::Player), "any team of a vehicle");
		});

	InSuite.Add("OverlapTracker: reports who entered and who left between updates", [](TestContext& InContext)
		{
			model::OverlapTracker Tracker;
			TArray<std::uint64_t> Entered;
			TArray<std::uint64_t> Exited;
			Tracker.Update({ 1, 2 }, Entered, Exited);
			InContext.ExpectEqual(Entered.Size(), size_t(2), "both entered at first");
			InContext.ExpectEqual(Exited.Size(), size_t(0), "nobody left yet");
			Tracker.Update({ 2, 3 }, Entered, Exited);
			InContext.Expect(Entered.Size() == 1 && Entered[0] == 3, "three entered");
			InContext.Expect(Exited.Size() == 1 && Exited[0] == 1, "one left");
			Tracker.Update({ 2, 3 }, Entered, Exited);
			InContext.Expect(Entered.IsEmpty() && Exited.IsEmpty(), "no change, no events");
			InContext.Expect(Tracker.IsInside(2) && !Tracker.IsInside(1), "the inside set follows");
		});
}
} // namespace game::tests
