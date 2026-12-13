#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/ReplayTests.h"

#include <sstream>
#include <string>

#include "model/base/BinaryStream.h"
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
					const std::string Bytes{ Stream.str() };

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
					const auto Packed{ Compressor.Compress(Data) };
					InContext.Expect(Packed && Packed->size() < Data.size() / 10, "repeated data packs well");
					InContext.Expect(Packed && Compressor.Decompress(*Packed) == Data, "unpacks to the same bytes");
					InContext.Expect(!Compressor.Decompress("garbage!"), "damaged data gives nothing");
					InContext.Expect(!Compressor.Decompress(""), "empty data gives nothing"); });

	InSuite.Add("Replay: preconditions, frames and commands round trip and play on their frames", [](TestContext& InContext)
		{
					model::ReplayPreconditions Before;
					Before.Level = "level_1";
					Before.LevelData = "{}";
					Before.LevelIndex = 3;
					Before.Difficulty = "hard";
					Before.Upgrades.PushBack({ "armor", 2 });
					Before.LevelDeaths = 1;
					std::stringstream Live;
					model::ReplayRecorder Recorder;
					Recorder.Start(42, Before, &Live);
					model::SeatLoadout Owner;
					Owner.Colors.bHull = true;
					Owner.Colors.Hull = model::Color(1, 2, 3);
					Recorder.AddLoadout(0, Owner);
					for (int Frame = 1; Frame <= 100; ++Frame)
					{
						Recorder.AddFrame(Frame == 2 ? 33000u : 6944u);
						Recorder.SetDueEvents(Frame == 2 ? 3u : 0u);
						if (Frame == 3)
						{
							Recorder.Add("player", ECommandType::MoveLeft);
							Recorder.Add("player", ECommandType::StartFiring);
						}
						if (Frame == 50)
						{
							model::SeatLoadout Guest;
							Guest.Upgrades.PushBack({ "armor", 3 });
							Guest.DamageSteps = 2;
							Recorder.AddLoadout(1, Guest);
						}
						if (Frame == 60)
						{
							Recorder.AddCheck(7);
						}
						if (Frame == 90)
						{
							Recorder.Add("player", ECommandType::Stop);
						}
					}

					std::stringstream Stream;
					Recorder.GetReplay().Write(Stream);
					InContext.Expect(Stream.str() == Live.str(), "the live stream is the same file");
					InContext.Expect(model::Replay::HasMagic(Stream.str()), "recognized");
					std::stringstream In(Stream.str());
					const auto Loaded{ model::Replay::Read(In) };
					InContext.Expect(Loaded && Loaded->Seed == 42 && Loaded->Frames.Size() == 100 && Loaded->Commands.Steps.Size() == 3, "seed, frames and commands");
					if (!Loaded)
					{
						return;
					}
					const model::ReplayPreconditions& Back{ Loaded->Preconditions };
					InContext.Expect(Back.Level == "level_1" && Back.LevelIndex == 3 && Back.Difficulty == "hard" && Back.LevelDeaths == 1, "preconditions");
					InContext.Expect(Back.Upgrades.Size() == 1 && Back.Upgrades[0].second == 2, "upgrades");
					const model::SeatLoadout* const First = Loaded->FindLoadout(0, 0);
					InContext.Expect(First && First->Colors.bHull && First->Colors.Hull.B == 3, "the owner's loadout from before the first frame");
					InContext.Expect(!Loaded->FindLoadout(1, 49), "a guest has none before joining");
					const model::SeatLoadout* const Guest = Loaded->FindLoadout(1, 50);
					InContext.Expect(Guest && Guest->DamageSteps == 2 && Guest->Upgrades.Size() == 1 && Guest->Upgrades[0].second == 3, "the guest's loadout from the join on");

					model::Replay Older{ Recorder.GetReplay() };
					Older.Loadouts.Clear();
					std::stringstream OlderStream;
					Older.Write(OlderStream);
					std::string Bytes{ OlderStream.str() };
					Bytes[4] = 2; // the version, after the four magic bytes
					std::stringstream OlderIn(Bytes);
					InContext.Expect(model::Replay::Read(OlderIn).has_value(), "a version 2 file still reads");
					Bytes[4] = 3;
					std::stringstream PreviousIn(Bytes);
					const auto Previous{ model::Replay::Read(PreviousIn) };
					InContext.Expect(Previous && Previous->Version == 3 && Previous->Version < model::Replay::SeatTotalsVersion, "a version 3 file is checked without the seat totals");
					InContext.Expect(Loaded->Frames[1].Microseconds == 33000 && Loaded->Frames[1].DueEvents == 3, "frame length and due events");

					std::string Log;
					std::uint32_t Tick{ 0 };
					model::ReplayPlayer Player(*Loaded, [&Log, &Tick](const std::string&, const ECommandType InCommand)
						{ Log += std::to_string(Tick) + ":" + std::string(model::GetCommandName(InCommand)) + " "; });
					for (Tick = 1; Tick <= 100; ++Tick)
					{
						Player.Update(Tick);
					}
					InContext.ExpectEqual(Log, std::string("3:move_left 3:start_firing 90:stop "), "each command on its frame, in order");
					InContext.Expect(Player.IsFinished(), "finished after the last one");
					InContext.Expect(Player.Verify(60, 7) && !Player.Verify(60, 8) && Player.GetFirstMismatch() == 60, "a differing state is reported");

					std::stringstream Crashed(Stream.str().substr(0, Stream.str().size() - 3));
					const auto Partial{ model::Replay::Read(Crashed) };
					InContext.Expect(Partial && Partial->Frames.Size() >= 98, "a file cut by a crash keeps what was written");
					std::stringstream NoHeader(Stream.str().substr(0, 10));
					InContext.Expect(!model::Replay::Read(NoHeader), "without a header it is rejected"); });

	InSuite.Add("Script: command steps survive JSON", [](TestContext& InContext)
		{
					model::ReplayRecorder Recorder;
					Recorder.Start(1, model::ReplayPreconditions());
					for (int Frame = 0; Frame < 5; ++Frame)
					{
						Recorder.AddFrame(1000);
					}
					Recorder.Add("player", ECommandType::SwitchWeapon);
					const model::JsonValue Json{ Recorder.GetReplay().Commands.ToJson() };
					const model::JsonValue& Step{ Json["steps"].GetArray()[0] };
					InContext.Expect(Step.GetString("command", "") == "switch_weapon" && Step.GetInt("tick", 0) == 5, "command and tick are written"); });
}
