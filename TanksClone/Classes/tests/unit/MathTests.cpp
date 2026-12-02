#include "tests/unit/HeadlessOnly.h"
#include "MathTests.h"

#include <string>

#include "core/JsonConfigNode.h"
#include "model/JsonValue.h"
#include "model/MathTypes.h"
#include "model/Random.h"
#include "templates/TContainers.h"
#include "templates/TStoredString.h"
#include "tests/TestFramework.h"
#include "tests/TestSelection.h"
#include "tests/unit/UnitTestHelpers.h"
#include "ui/CocosConvert.h"


void game::tests::AddMathTests(TestSuite& InSuite)
{
	using model::Color;
	using model::RectF;
	using model::Vec2f;

	InSuite.Add("Vec2f: arithmetic, length, normalize", [](TestContext& InContext)
		{
					const Vec2f A(3.0f, 4.0f);
					InContext.Expect(A + Vec2f(1.0f, 1.0f) == Vec2f(4.0f, 5.0f), "addition");
					InContext.Expect(A - Vec2f(1.0f, 1.0f) == Vec2f(2.0f, 3.0f), "subtraction");
					InContext.Expect(A * 2.0f == Vec2f(6.0f, 8.0f) && 2.0f * A == Vec2f(6.0f, 8.0f), "scaling");
					InContext.Expect(-A == Vec2f(-3.0f, -4.0f), "negation");
					InContext.ExpectNear(A.Length(), 5.0f, 0.0001f, "length");
					InContext.ExpectNear(A.Dot(Vec2f(1.0f, 0.0f)), 3.0f, 0.0001f, "dot");
					InContext.ExpectNear(A.Normalized().Length(), 1.0f, 0.0001f, "normalized length");
					InContext.Expect(Vec2f().Normalized() == Vec2f(), "zero stays zero");
					InContext.ExpectNear(Vec2f().DistanceTo(A), 5.0f, 0.0001f, "distance"); });

	InSuite.Add("RectF: bounds, contains, intersects", [](TestContext& InContext)
		{
					const RectF Box(0.0f, 0.0f, 64.0f, 32.0f);
					InContext.Expect(Box.GetMaxX() == 64.0f && Box.GetMaxY() == 32.0f, "max corner");
					InContext.Expect(Box.GetCenter() == Vec2f(32.0f, 16.0f), "center");
					InContext.Expect(RectF::FromCenter(Vec2f(32.0f, 16.0f), Vec2f(64.0f, 32.0f)) == Box, "from center");
					InContext.Expect(Box.Contains(Vec2f(64.0f, 32.0f)), "edges are inside");
					InContext.Expect(!Box.Contains(Vec2f(64.1f, 0.0f)), "outside point");
					InContext.Expect(Box.Intersects(RectF(63.0f, 31.0f, 10.0f, 10.0f)), "overlap");
					InContext.Expect(!Box.Intersects(RectF(64.0f, 0.0f, 10.0f, 10.0f)), "touching edges do not intersect"); });

	InSuite.Add("JsonValue: parses objects, arrays and scalars without the engine", [](TestContext& InContext)
		{
					bool bOk = false;
					const model::JsonValue Root = model::JsonValue::Parse(R"({"name":"heavy","health":4,"speed":1.5,"boss":true,"spawners":[1,2,3],"ai":{"think":0.25}})", &bOk);
					const model::JsonValue Position(model::Vec2f{ 2.5f, -3.0f });
					InContext.Expect(bOk && Root.IsObject(), "object parsed");
					InContext.Expect(Root.GetString("name", "") == "heavy", "string");
					InContext.Expect(Root.GetInt("health", 0) == 4, "int");
					InContext.ExpectNear(Root.GetFloat("speed", 0.0f), 1.5f, 0.0001f, "float");
					InContext.ExpectNear(Root.GetFloat("health", 0.0f), 4.0f, 0.0001f, "an int reads as a float");
					InContext.Expect(Root.GetBool("boss", false), "bool");
					InContext.Expect(Root["spawners"].GetArray().Size() == 3 && Root["spawners"].GetArray()[2].AsInt() == 3, "array");
					InContext.Expect(Position.IsArray() && Position.GetArray().Size() == 2
						&& Position.GetArray()[0].AsFloat() == 2.5f && Position.GetArray()[1].AsFloat() == -3.0f, "Vec2f as [x, y]");
					InContext.ExpectNear(Root["ai"].GetFloat("think", 0.0f), 0.25f, 0.0001f, "nested object"); });

	InSuite.Add("JsonValue: fallbacks for missing keys, wrong types and bad text", [](TestContext& InContext)
		{
					const model::JsonValue Root = model::JsonValue::Parse(R"({"health":"many"})");
					InContext.Expect(Root.GetInt("health", 7) == 7, "wrong type gives the fallback");
					InContext.Expect(Root.GetInt("armor", 2) == 2, "missing key gives the fallback");
					InContext.Expect(!Root.Has("armor") && Root["armor"].IsNull(), "missing key reads as null");
					InContext.Expect(Root["health"]["deeper"].IsNull(), "a lookup into a non-object is null");
					bool bOk = true;
					const model::JsonValue Broken = model::JsonValue::Parse("{\"health\": ", &bOk);
					InContext.Expect(!bOk && Broken.IsNull(), "a syntax error is reported"); });

	InSuite.Add("IConfigNode: typed reads, defaults, Vec2f, Color and arrays", [](TestContext& InContext)
		{
					bool bOk = false;
					const auto Root = JsonConfigNode::Parse(R"({"speed":1.5,"lives":3,"boss":true,"name":"heavy","spawn":[2,5],"tint":[10,20,30],"bad_tint":[1,2],"waves":[{"count":4},{"count":6}]})", "test", &bOk);
					InContext.Expect(bOk, "parsed");
					InContext.ExpectNear(Root->GetValue<float>("speed"), 1.5f, 0.0001f, "float");
					InContext.Expect(Root->GetValue<int>("lives") == 3 && Root->GetValue<bool>("boss"), "int and bool");
					InContext.Expect(Root->GetValue<std::string>("name") == "heavy", "string");
					InContext.Expect(Root->GetValue<model::Vec2f>("spawn") == model::Vec2f(2.0f, 5.0f), "Vec2f from [x, y]");
					InContext.Expect(Root->GetValue<model::Color>("tint") == model::Color(10, 20, 30, 255), "Color from [r, g, b]");
					model::Color Tint(1, 1, 1);
					InContext.Expect(!Root->TryRead("bad_tint", Tint) && Tint == model::Color(1, 1, 1), "a short color is rejected and Out stays");
					InContext.Expect(Root->GetValueOr("armor", 2) == 2 && Root->GetValueOr("name", "x") == "heavy", "GetValueOr");
					InContext.Expect(Root->GetValue<int, false>("speed") == 1, "a float reads as int");
					InContext.Expect(Root->GetValue<int, false>("name") == 0, "a wrong type gives zero");
					const model::IConfigNode* const Waves = Root->FindChild("waves");
					InContext.Expect(Waves && Waves->GetItemCount() == 2 && Waves->GetItem(1)->GetValue<int>("count") == 6, "array of objects");
					InContext.Expect(!Root->Has("missing") && !Waves->GetItem(5), "missing key and index"); });

	InSuite.Add("IConfigNode: vectors, maps and types that read themselves", [](TestContext& InContext)
		{
					const auto Root = JsonConfigNode::Parse(R"({"rewards":[1,2,3],"bad":[1,"x"],"costs":{"armor":20,"speed":15},"waves":[{"count":4,"delay":1.5},{"count":6}]})", "test");
					InContext.Expect(Root->GetValue<TArray<int>>("rewards") == TArray<int>{ 1, 2, 3 }, "vector of ints");
					TArray<int> Untouched{ 9 };
					InContext.Expect(!Root->TryRead("bad", Untouched) && Untouched == TArray<int>{ 9 }, "a bad item rejects the whole vector");
					const auto Costs = Root->GetValue<TMap<FPersistentString, int>>("costs");
					InContext.Expect(Costs.Size() == 2 && Costs.Find("armor") != nullptr && *Costs.Find("armor") == 20 && Costs.Find("speed") != nullptr && *Costs.Find("speed") == 15, "map by key");
					const auto Waves = Root->GetValue<TArray<TestWaveDef>>("waves");
					InContext.Expect(Waves.Size() == 2 && Waves[0].Count == 4 && Waves[1].Count == 6, "custom type via FromConfig");
					InContext.ExpectNear(Waves[0].Delay, 1.5f, 0.0001f, "custom type reads its own keys");
					InContext.ExpectNear(Waves[1].Delay, 0.0f, 0.0001f, "custom type default for a missing key");
					InContext.Expect(Root->GetInt("missing") == 0 && Root->GetString("missing").empty(), "short forms"); });

	InSuite.Add("TestSelection: --test modes pick their modules", [](TestContext& InContext)
		{
					const TestSelection None = TestSelection::Parse("TanksClone.exe --showcase out");
					InContext.Expect(None.IsEmpty() && None.bValid, "no --test: nothing selected");

					const TestSelection Plain = TestSelection::Parse("TanksClone.exe --test --background");
					InContext.Expect(Plain.bUnit && Plain.bFields && !Plain.bCampaign && !Plain.bBenchmark && !Plain.bMenu, "plain --test is short");

					const TestSelection Menu = TestSelection::Parse("TanksClone.exe --test=menu");
					InContext.Expect(Menu.bMenu && !Menu.bUnit && !Menu.HasLevelCases(), "menu only");

					const TestSelection Benchmark = TestSelection::Parse("TanksClone.exe --test=benchmark");
					InContext.Expect(Benchmark.bBenchmark && !Benchmark.bFields && !Benchmark.bCampaign && !Benchmark.bUnit, "benchmark only");

					const TestSelection Campaign = TestSelection::Parse("--background --test=campaign");
					InContext.Expect(Campaign.bCampaign && !Campaign.bFields && !Campaign.bMenu, "campaign only");

					const TestSelection Full = TestSelection::Parse("TanksClone.exe --test=full");
					InContext.Expect(Full.bUnit && Full.bFields && Full.bCampaign && Full.bBenchmark && Full.bMenu && Full.bCrash, "full has everything");
					const TestSelection AudioOnly = TestSelection::Parse("game.exe --test=audio");
					InContext.Expect(AudioOnly.bAudio && !AudioOnly.bUnit && !AudioOnly.bMenu && !AudioOnly.IsEmpty(), "audio only");

					const TestSelection Crash = TestSelection::Parse("TanksClone.exe --test=crash --background");
					InContext.Expect(Crash.bCrash && !Crash.bUnit && !Crash.HasLevelCases() && !Crash.IsEmpty(), "crash only");

					const TestSelection Unknown = TestSelection::Parse("TanksClone.exe --test=nonsense");
					InContext.Expect(!Unknown.bValid && Unknown.bUnit && Unknown.bFields && !Unknown.bMenu, "unknown mode: short, marked invalid");

					InContext.Expect(TestSelection::Parse("TanksClone.exe --testing").IsEmpty(), "a longer word is not --test"); });

	InSuite.Add("Random: the same seed gives the same sequence, ranges are inclusive", [](TestContext& InContext)
		{
					model::Random First(42);
					model::Random Second(42);
					bool bSame = true;
					bool bInRange = true;
					bool bHitMin = false;
					bool bHitMax = false;
					for (int Index = 0; Index < 1000; ++Index)
					{
						const int Value = First.Int(-2, 3);
						bSame = bSame && Value == Second.Int(-2, 3);
						bInRange = bInRange && Value >= -2 && Value <= 3;
						bHitMin = bHitMin || Value == -2;
						bHitMax = bHitMax || Value == 3;
						const float Fraction = First.Float(0.5f, 1.5f);
						bSame = bSame && Fraction == Second.Float(0.5f, 1.5f);
						bInRange = bInRange && Fraction >= 0.5f && Fraction <= 1.5f;
					}
					InContext.Expect(bSame, "two generators with one seed agree");
					InContext.Expect(bInRange && bHitMin && bHitMax, "Int covers both bounds and nothing outside");
					First.SetSeed(42);
					model::Random Fresh(42);
					InContext.Expect(First.NextUInt32() == Fresh.NextUInt32(), "SetSeed restarts the sequence");
					InContext.Expect(model::Random(1).NextUInt32() != model::Random(2).NextUInt32(), "different seeds differ");
					InContext.Expect(First.Chance(1.0f) && !First.Chance(0.0f), "chance 1 always, chance 0 never"); });

	InSuite.Add("CocosConvert: model types round-trip through cocos2d types", [](TestContext& InContext)
		{
					const Vec2f Point(12.5f, -3.0f);
					InContext.Expect(view::cocos::FromCocos(view::cocos::ToCocos(Point)) == Point, "Vec2f");
					const RectF Box(1.0f, 2.0f, 3.0f, 4.0f);
					InContext.Expect(view::cocos::FromCocos(view::cocos::ToCocos(Box)) == Box, "RectF");
					const cocos2d::Rect CocosBox = view::cocos::ToCocos(Box);
					InContext.Expect(CocosBox.containsPoint(cocos2d::Vec2(4.0f, 6.0f)) == Box.Contains(Vec2f(4.0f, 6.0f)), "same edge rule as cocos2d");
					const Color Tint(10, 20, 30, 40);
					InContext.Expect(view::cocos::FromCocos(view::cocos::ToCocos(Tint)) == Tint, "Color"); });
}
