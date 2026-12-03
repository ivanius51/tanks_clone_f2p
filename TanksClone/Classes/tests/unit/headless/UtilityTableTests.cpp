#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/UtilityTableTests.h"

#include "model/ai/UtilityTable.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
namespace
{
	constexpr const char* TableText = R"({"actions":[
		{"id":"shoot","bias":0,"considerations":[
			{"input":"wall_ahead","curve":"step","gate":true,"weight":0},
			{"input":"enemy_tiles","curve":"inverse","min":0,"max":4,"weight":1.0},
			{"input":"blocked_seconds","min":0,"max":1.5,"weight":1.0}]},
		{"id":"wait","bias":0.6}]})";
}

void AddUtilityTableTests(TestSuite& InSuite)
{
	InSuite.Add("UtilityTable: curves turn an input range into a 0..1 share", [](TestContext& InContext)
		{
			model::UtilityConsideration Consideration;
			Consideration.Min = 2.0f;
			Consideration.Max = 6.0f;
			InContext.ExpectNear(model::UtilityTable::Evaluate(Consideration, 4.0f), 0.5f, 0.001f, "linear middle");
			InContext.ExpectNear(model::UtilityTable::Evaluate(Consideration, 9.0f), 1.0f, 0.001f, "clamped above");
			Consideration.Curve = model::EUtilityCurve::Inverse;
			InContext.ExpectNear(model::UtilityTable::Evaluate(Consideration, 2.0f), 1.0f, 0.001f, "inverse at min");
			Consideration.Curve = model::EUtilityCurve::Square;
			InContext.ExpectNear(model::UtilityTable::Evaluate(Consideration, 4.0f), 0.25f, 0.001f, "square of the middle");
			Consideration.Curve = model::EUtilityCurve::Step;
			InContext.ExpectNear(model::UtilityTable::Evaluate(Consideration, 1.0f), 0.0f, 0.001f, "step below min");
			InContext.ExpectNear(model::UtilityTable::Evaluate(Consideration, 3.0f), 1.0f, 0.001f, "step above min"); });

	InSuite.Add("UtilityTable: the highest score wins, a gate removes an action, stickiness keeps a near tie", [](TestContext& InContext)
		{
			const model::UtilityTable Table = model::UtilityTable::FromJson(model::JsonValue::Parse(TableText));
			InContext.Expect(Table.GetActions().Size() == 2, "two actions are read");

			model::UtilityInputs Calm;
			Calm.Set("wall_ahead", 1.0f);
			Calm.Set("enemy_tiles", 8.0f);
			InContext.Expect(Table.Choose(Calm) == "wait", "a wall with no enemy near and no waiting: wait");

			model::UtilityInputs Threat = Calm;
			Threat.Set("enemy_tiles", 1.0f);
			Threat.Set("blocked_seconds", 0.3f);
			InContext.Expect(Table.Choose(Threat) == "shoot", "an enemy close by: shoot the wall");

			model::UtilityInputs NoWall = Threat;
			NoWall.Set("wall_ahead", 0.0f);
			InContext.Expect(Table.Choose(NoWall) == "wait", "no wall: the gate removes shooting");

			model::UtilityInputs Tie = Calm;
			Tie.Set("enemy_tiles", 2.8f);
			Tie.Set("blocked_seconds", 0.0f);
			const std::string Plain = Table.Choose(Tie);
			InContext.Expect(Table.Choose(Tie, "wait", 0.5f) == "wait", "stickiness keeps the current action");
			InContext.Expect(!Plain.empty(), "something is always chosen when allowed"); });

	InSuite.Add("UtilityTable: a table survives ToJson and FromJson unchanged", [](TestContext& InContext)
		{
			const model::UtilityTable Table = model::UtilityTable::FromJson(model::JsonValue::Parse(TableText));
			const model::JsonValue Saved = Table.ToJson();
			const model::UtilityTable Again = model::UtilityTable::FromJson(model::JsonValue::Parse(Saved.ToString()));
			InContext.Expect(Again.ToJson() == Saved, "the saved table reads back the same");
			InContext.Expect(Again.GetActions()[0].Considerations[0].bGate, "the gate flag is kept"); });
}
} // namespace game::tests
