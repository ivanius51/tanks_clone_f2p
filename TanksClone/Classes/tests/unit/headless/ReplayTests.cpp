#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/ReplayTests.h"

#include <sstream>
#include <string>

#include "model/base/BinaryStream.h"
#include "model/base/FixedStep.h"
#include "model/replay/Replay.h"
#include "platform/ZlibCompressor.h"
#include "tests/framework/TestFramework.h"


void game::tests::AddReplayTests(TestSuite& InSuite)
{
	using model::ECommandType;

	InSuite.Add("BinaryStream: values round trip, short data fails", [](TestContext& InContext)
		{
					std::stringstream Stream;
					model::BinaryWriter Writer(Stream);
					Writer.WriteVarUint(300);
					Writer.WriteU64(0x0123456789ABCDEFull);
					Writer.WriteFloat(-1.5f);
					Writer.WriteString("tank");
					Writer.WriteJson(model::JsonValue::Parse(R"({"hp":3})"));
					const std::string Bytes = Stream.str();

					std::stringstream In(Bytes);
					model::BinaryReader Reader(In);
					InContext.Expect(Reader.ReadVarUint() == 300, "varint");
					InContext.Expect(Reader.ReadU64() == 0x0123456789ABCDEFull, "u64");
					InContext.Expect(Reader.ReadFloat() == -1.5f, "float");
					InContext.Expect(Reader.ReadString() == "tank", "string");
					InContext.Expect(Reader.ReadJson().GetInt("hp", 0) == 3 && Reader.IsOk(), "json");

					std::stringstream Short(Bytes.substr(0, 5));
					model::BinaryReader Broken(Short);
					Broken.ReadVarUint();
					Broken.ReadU64();
					InContext.Expect(!Broken.IsOk() && Broken.ReadU32() == 0, "short data is reported and reads zero"); });

	InSuite.Add("Compressor: packs and unpacks, rejects damaged data", [](TestContext& InContext)
		{
					const platform::ZlibCompressor Compressor;
					const std::string Data(4000, 'a');
					const auto Packed = Compressor.Compress(Data);
					InContext.Expect(Packed && Packed->size() < Data.size() / 10, "repeated data packs well");
					InContext.Expect(Packed && Compressor.Decompress(*Packed) == Data, "unpacks to the same bytes");
					InContext.Expect(!Compressor.Decompress("garbage!"), "damaged data gives nothing");
					InContext.Expect(!Compressor.Decompress(""), "empty data gives nothing"); });

	InSuite.Add("FixedStep: equal steps from uneven frames, bounded after a stall", [](TestContext& InContext)
		{
					model::FixedStep Steps(0.1f, 3);
					InContext.Expect(Steps.Advance(0.05f) == 0, "half a step waits");
					InContext.Expect(Steps.Advance(0.05f) == 1, "the second half completes it");
					InContext.Expect(Steps.Advance(0.25f) == 2, "a long frame runs two");
					InContext.Expect(Steps.Advance(10.0f) == 3, "a stall is capped");
					InContext.Expect(Steps.Advance(0.0f) <= 1, "the backlog is dropped");

					model::FixedStep Exact;
					int Total = 0;
					for (int Frame = 0; Frame < 600; ++Frame)
					{
						Total += Exact.Advance(model::FixedStep::DefaultSeconds);
					}
					InContext.ExpectEqual(Total, 600, "exact frames give exactly one step each"); });

	InSuite.Add("Replay: records, saves and plays commands on their steps", [](TestContext& InContext)
		{
					model::ReplayRecorder Recorder;
					Recorder.Start(42, 1.0f / 60.0f, "level_1", "{}");
					Recorder.Add(3, "player", ECommandType::MoveLeft);
					Recorder.Add(3, "player", ECommandType::StartFiring);
					Recorder.Add(900, "player", ECommandType::Stop);
					Recorder.AddCheck(60, 7);

					std::stringstream Stream;
					Recorder.GetReplay().Write(Stream);
					std::stringstream In(Stream.str());
					const auto Loaded = model::Replay::Read(In);
					InContext.Expect(Loaded && Loaded->Seed == 42 && Loaded->Level == "level_1" && Loaded->Commands.Steps.Size() == 3, "header and commands");
					if (!Loaded)
					{
						return;
					}

					std::string Log;
					std::uint32_t Tick = 0;
					model::ReplayPlayer Player(*Loaded, [&Log, &Tick](const std::string&, const ECommandType InCommand)
						{ Log += std::to_string(Tick) + ":" + std::string(model::GetCommandName(InCommand)) + " "; });
					for (Tick = 1; Tick <= 1000; ++Tick)
					{
						Player.Update(Tick);
					}
					InContext.ExpectEqual(Log, std::string("3:move_left 3:start_firing 900:stop "), "each command on its step, in order");
					InContext.Expect(Player.IsFinished(), "finished after the last one");
					InContext.Expect(Player.Verify(60, 7) && !Player.Verify(60, 8) && Player.GetFirstMismatch() == 60, "a differing state is reported");

					std::stringstream Cut(Stream.str().substr(0, 20));
					InContext.Expect(!model::Replay::Read(Cut), "a cut file is rejected"); });

	InSuite.Add("Script: command steps survive JSON", [](TestContext& InContext)
		{
					model::ReplayRecorder Recorder;
					Recorder.Start(1, 1.0f / 60.0f, "a", "");
					Recorder.Add(5, "player", ECommandType::SwitchWeapon);
					const model::JsonValue Json = Recorder.GetReplay().Commands.ToJson();
					const model::JsonValue& Step = Json["steps"].GetArray()[0];
					InContext.Expect(Step.GetString("command", "") == "switch_weapon" && Step.GetInt("tick", 0) == 5, "command and tick are written"); });
}
