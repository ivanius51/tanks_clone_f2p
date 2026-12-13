#include "tests/TestRunner.h"
#include "view/cocos/HeadlessVisuals.h"
#include "ui/CocosConvert.h"
#include "tests/NodeOf.h"

#include <algorithm>
#include <cctype>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string_view>
#include <thread>

#include "services/ProfileManager.h"
#include "core/BuildInfo.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/GameData.h"
#include "game/components/Buff.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/LevelLoader.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/control/GameCommand.h"
#include "game/objects/Vehicle.h"
#include "model/base/Profiler.h"
#include "model/base/Random.h"
#include "scenes/GameScene.h"
#include "base/ccUtils.h"
#include "services/ResourceHolder.h"
#include "services/ResourceManager.h"
#include "platform/AllocationCounter.h"
#include "platform/CrashReporter.h"
#include "platform/FfmpegFrameSink.h"
#include "platform/cocos/CocosFrameCapture.h"
#include "tests/CrashTests.h"
#include "tests/world/TileMergeBenchmark.h"
#include "ui/GraphicsBenchmark.h"
#include "tests/AudioTests.h"
#include "tests/MenuTests.h"
#include "tests/framework/EngineSandbox.h"
#include "tests/framework/TestFramework.h"
#include "tests/TestSelection.h"
#include "platform/cocos/CocosClockDriver.h"
#include "tests/UnitTests.h"
#include "templates/TContainers.h"

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32 || _WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace game
{
namespace tests
{

	namespace
	{
		// Fixed seeds make every autotest run play out the same way.
		constexpr std::uint64_t UnitTestSeed{ 20261120 };
		constexpr std::uint64_t LevelTestSeed{ 1000 };

		// The whole run is killed after this many real seconds (--max-time=<seconds> changes it), so a hang never blocks a build.
		constexpr int DefaultMaxRunSeconds{ 30 };
		constexpr int TimeoutExitCode{ 124 };

		// How long one level may take (game seconds).
		constexpr float LevelTimeout{ 150.0f };
		// The campaign grows: each of its levels gets a short run, the bot only has to show the level plays.
		// Game seconds per enemy a campaign level may take, never less than the floor: a 60-enemy level needs far longer than a 6-enemy one.
		constexpr float CampaignLevelSeconds{ 60.0f };
		constexpr float CampaignSecondsPerEnemy{ 8.0f };
		constexpr float NoTimeLimitSeconds{ 3600.0f };

		/** A switch on the command line (Windows only; elsewhere always off). */
		bool HasFlag(const std::string_view InFlag)
		{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			return std::string_view(GetCommandLineA()).find(InFlag) != std::string_view::npos;
#else
			return false;
#endif
		}

		// The level tests advance the game in fixed steps, as many as fit the budget of a frame, so a case plays out
		// the same at any frame rate (a window in the background gets ~20 FPS).
		constexpr float FixedStep{ 1.0f / 60.0f };
		constexpr int MaxStepsPerFrame{ 16 };
		constexpr float DefaultBackgroundSpeed{ 120.0f };
		constexpr auto StepBudget{ std::chrono::milliseconds(12) };
		// With --record=<folder> a level case plays at video speed: two fixed steps per drawn frame (30 frames per second of game time).
		constexpr int RecordStepsPerFrame{ 2 };
		constexpr int MaxRecordFrames{ 3600 };
		constexpr int RecordFramesPerSecond{ 30 };

		// A level the bot is expected to win.
		struct LevelCase
		{
			std::string Name;
			LevelData Level;
			bool bLoaded{ true };
			bool bMustWin{ false };
			bool bStartWithoutShells{ false }; // the bot has to fight with the machine gun
			bool bBulletClash{ false };
			bool bInvulnerable{ false };	 // the player cannot die, so the level plays out whatever the bot does
			float TimeLimit{ 150.0f };		 // game seconds before the case is stopped
			bool bDriveThroughWall{ false }; // no bot: the test drives the tank up through the wall row, firing the cannon
			float CrowdSeconds{ 0.0f };		 // > 0: a crowd test: the player cannot die, tanks must never stay inside each other
			int SimSteps{ 0 };				 // > 0: a simulation benchmark: this many fixed steps run in a tight loop, nothing is drawn
			std::uint64_t Seed{ 0 };		 // the same in the short and the full run, whatever cases are skipped
		};

		constexpr int WallRow{ 5 };
		// Two tanks may touch for a moment (one drives into the other's spawn point), never for longer.
		constexpr float MaxOverlapSeconds{ 1.0f };
		constexpr int SimBenchSteps{ 1000 };
		constexpr int SimBenchWarmupSteps{ 120 };
		constexpr float SimBenchStepSeconds{ 1.0f / 120.0f };
		constexpr std::int64_t SimBenchMaxLiveGrowthBytes{ 8 * 1024 * 1024 };

		struct RunState
		{
			std::string ReportText;
			int Failed{ 0 };
			TestSelection Selection;
			TArray<LevelCase> Cases;
			TArray<TestResult> Results;
			size_t Index{ 0 };
			view::cocos::GameScene* CurrentScene{ nullptr };
			bool bFinished{ false };
			bool bWon{ false };
			bool bCrossed{ false };
			AllocationCounter::Snapshot CrowdAllocStart;
			bool bSimBenchPending{ false }; // the loop runs after the scheduler's update, never inside it
			std::string SimBenchLine;
			std::string SimMemoryLine;
			std::int64_t SimLiveGrowthBytes{ 0 };
			std::chrono::steady_clock::time_point CrowdStartTime;
			std::chrono::steady_clock::time_point CrowdLastTick;
			int CrowdFrames{ 0 };
			double CrowdWorstFrameMs{ 0.0 };
			double CrowdStepMs{ 0.0 };														 // the part of the frames spent in fixed steps; the rest is drawing
			bool bPrepared{ false };														 // the case's start conditions are applied to the new player's tank
			TMap<std::pair<const GameObjectState*, const GameObjectState*>, float> Overlaps; // how long each pair has overlapped
			float WorstOverlap{ 0.0f };
			float LastElapsed{ 0.0f };
			int Token{ 0 }; // the address is used as the scheduler target
			cocos2d::EventListenerCustom* Stepper{ nullptr };
			float FastSpeed{ 0.0f };	 // > 4: "--test-speed" runs this many times real time as fixed steps per drawn frame
			std::string RecordFolder;	 // --record=<folder>: frames of every level case; the folder of a case that passes is deleted
			bool bRecordPassed{ false }; // --record-all keeps the frames of passing cases too
			int RecordFrame{ 0 };
			bool bCapturePending{ false };
			std::unique_ptr<ports::IFrameSink> Sink; // video of the running case; without ffmpeg the frames are saved as pictures
			std::string SinkPath;
			bool bSinkTried{ false };
		};

		RunState GState;

		LevelData OpenFieldLevel()
		{
			LevelData CurrentLevel{ LevelLoader::CreateEmpty() };
			CurrentLevel.Rows[GridRows - 1][GridColumns / 2] = tiles::PlayerSpawn;
			CurrentLevel.Rows[0][1] = tiles::EnemySpawn;
			CurrentLevel.TotalEnemies = 1;
			CurrentLevel.MaxAlive = 1;
			CurrentLevel.EnemyIds = { FPersistentString{ "Basic" } };
			return CurrentLevel;
		}

		LevelData WallsLevel()
		{
			LevelData CurrentLevel{ OpenFieldLevel() };
			for (int Column = 3; Column < 13; ++Column)
			{
				CurrentLevel.Rows[5][Column] = tiles::Brick;
			}
			CurrentLevel.TotalEnemies = 2;
			CurrentLevel.MaxAlive = 2;
			CurrentLevel.Rows[0][14] = tiles::EnemySpawn;
			return CurrentLevel;
		}

		LevelData FullWallLevel()
		{
			LevelData CurrentLevel{ OpenFieldLevel() };
			for (int Column = 0; Column < GridColumns; ++Column)
			{
				CurrentLevel.Rows[WallRow][Column] = tiles::Brick;
			}
			return CurrentLevel;
		}

		float WallLineY()
		{
			return (GridRows - WallRow - 0.5f) * TileSize;
		}

		// The player of the level under test: the previous level's tank may still exist for a frame.
		Vehicle* FindPlayerTank()
		{
			Vehicle* Found{ nullptr };
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&Found](Vehicle& InObject)
				{
			if (InObject.GetName() == PlayerName.View() && !InObject.IsDestroying() && InObject.GetVisual()
				&& tests::NodeOf(InObject)->getScene() == GState.CurrentScene)
			{
				Found = &InObject;
			} });
			return Found;
		}

		LevelData CrowdedLevel()
		{
			LevelData CurrentLevel{ LevelLoader::CreateEmpty() };
			CurrentLevel.Rows[GridRows - 1][GridColumns / 2] = tiles::PlayerSpawn;
			for (int Column = 0; Column < GridColumns; Column += 3)
			{
				CurrentLevel.Rows[0][Column] = tiles::EnemySpawn;
				CurrentLevel.Rows[4][Column] = tiles::EnemySpawn;
			}
			CurrentLevel.Rows[7][3] = tiles::Brick;
			CurrentLevel.Rows[7][12] = tiles::Brick;
			CurrentLevel.TotalEnemies = 40;
			CurrentLevel.MaxAlive = 12;
			CurrentLevel.SpawnInterval = 0.3f;
			CurrentLevel.EnemyIds.Clear();
			for (const auto& Enemy : GameContext::Get<EnemyCatalog>().GetAll())
			{
				CurrentLevel.EnemyIds.PushBack(Enemy.Id);
			}
			return CurrentLevel;
		}

		// The text after "<InKey>" up to the next space on the command line ("--test-speed=2" gives "2"); empty when absent.
		std::string ReadArgumentValue(const std::string_view InKey)
		{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			const std::string_view Line(GetCommandLineA());
			const size_t At{ Line.find(InKey) };
			if (At != std::string_view::npos)
			{
				const size_t Start{ At + InKey.size() };
				const size_t End{ Line.find(' ', Start) };
				return std::string(Line.substr(Start, End == std::string_view::npos ? std::string_view::npos : End - Start));
			}
#endif
			return std::string();
		}

		bool NameContains(const std::string& InName, const std::string& InPart)
		{
			std::string Name{ InName };
			std::string Part{ InPart };
			std::transform(Name.begin(), Name.end(), Name.begin(), [](const unsigned char InChar)
				{ return static_cast<char>(std::tolower(InChar)); });
			std::transform(Part.begin(), Part.end(), Part.begin(), [](const unsigned char InChar)
				{ return static_cast<char>(std::tolower(InChar)); });
			return Name.find(Part) != std::string::npos;
		}

		void AddCase(const LevelCase& InCase, const std::uint64_t InSlot)
		{
			// "--test-only=clash" keeps the level cases whose names contain the text.
			static const std::string OnlyPart = ReadArgumentValue("--test-only=");
			if (!OnlyPart.empty() && !NameContains(InCase.Name, OnlyPart))
			{
				return;
			}
			GState.Cases.PushBack(InCase);
			GState.Cases.Back().Seed = LevelTestSeed + InSlot;
		}

		void AddSimBenchCase(const int InBuiltinCount)
		{
			if (!GState.Selection.bSimBench)
			{
				return;
			}
			LevelCase Sim;
			Sim.Name = "Simulation speed: " + std::to_string(SimBenchSteps) + " fixed steps on the crowd level, no drawing";
			Sim.Level = CrowdedLevel();
			Sim.SimSteps = SimBenchSteps;
			AddCase(Sim, InBuiltinCount + 6);
		}

		void RunSimBench(view::cocos::GameScene& InScene)
		{
			cocos2d::Scheduler* const Scheduler = cocos2d::Director::getInstance()->getScheduler();
			const float PreviousTimeScale{ Scheduler->getTimeScale() };
			Scheduler->setTimeScale(1.0f);
			for (int Warmup = 0; Warmup < SimBenchWarmupSteps; ++Warmup)
			{
				Scheduler->update(SimBenchStepSeconds);
			}
			AllocationCounter::ResetPeak();
			const AllocationCounter::Snapshot Start{ AllocationCounter::Capture() };
			const float ElapsedBefore{ InScene.GetElapsed() };
			const std::chrono::steady_clock::time_point StartTime{ std::chrono::steady_clock::now() };
			double WorstStepMs{ 0.0 };
			std::chrono::steady_clock::time_point LastTick{ StartTime };
			for (int StepIndex = 0; StepIndex < SimBenchSteps; ++StepIndex)
			{
				Scheduler->update(SimBenchStepSeconds);
				const std::chrono::steady_clock::time_point Now{ std::chrono::steady_clock::now() };
				WorstStepMs = std::max(WorstStepMs, std::chrono::duration<double, std::milli>(Now - LastTick).count());
				LastTick = Now;
			}
			const double TotalMs{ std::chrono::duration<double, std::milli>(LastTick - StartTime).count() };
			Scheduler->setTimeScale(PreviousTimeScale);
			const AllocationCounter::Snapshot End{ AllocationCounter::Capture() };
			const double GameSeconds{ InScene.GetElapsed() - ElapsedBefore };
			GState.SimBenchLine = cocos2d::StringUtils::format("sim: %d steps of %.4f s (%.1f s of game time) in %.1f ms; %.0f ms per 1000 steps, %.1fx real time, worst step %.2f ms",
				SimBenchSteps, SimBenchStepSeconds, GameSeconds, TotalMs, TotalMs * 1000.0 / SimBenchSteps, GameSeconds * 1000.0 / std::max(TotalMs, 0.001), WorstStepMs);
			if (!AllocationCounter::IsEnabled())
			{
				return;
			}
			const std::uint64_t Allocs{ End.Allocations - Start.Allocations };
			GState.SimLiveGrowthBytes = End.LiveBytes - Start.LiveBytes;
			GState.SimMemoryLine = cocos2d::StringUtils::format("sim heap: %llu allocations (%.1f per step), %.1f MB allocated, peak live growth %.2f MB, live at the end %+.2f MB",
				static_cast<unsigned long long>(Allocs), static_cast<double>(Allocs) / SimBenchSteps,
				static_cast<double>(End.AllocatedBytes - Start.AllocatedBytes) / 1048576.0, static_cast<double>(End.PeakLiveBytes) / 1048576.0,
				static_cast<double>(GState.SimLiveGrowthBytes) / 1048576.0);
		}

		void ListenForSimBench()
		{
			static bool bListening{ false };
			if (bListening)
			{
				return;
			}
			bListening = true;
			cocos2d::Director::getInstance()->getEventDispatcher()->addCustomEventListener(cocos2d::Director::EVENT_AFTER_DRAW, [](cocos2d::EventCustom*)
				{
			if (!GState.bSimBenchPending || !GState.CurrentScene)
			{
				return;
			}
			GState.bSimBenchPending = false;
			RunSimBench(*GState.CurrentScene);
			GState.bFinished = true; });
		}

		void AddBenchmarkCase(const int InBuiltinCount)
		{
			if (!GState.Selection.bBenchmark)
			{
				return;
			}
			// --quality=<0-3> and --art-style=<0-2> pick what the crowd is drawn with, to compare frame times.
			DeviceSettings& Profile{ GameContext::Get<ProfileManager>().GetSettings() };
			for (int Value = 0; Value < 4; ++Value)
			{
				if (HasFlag("--quality=" + std::to_string(Value)))
				{
					Profile.GraphicsQualityLevel = Value;
				}
				if (HasFlag("--art-style=" + std::to_string(Value)))
				{
					Profile.ArtStyle = Value;
				}
			}
			GameContext::Get<ProfileManager>().ApplySettings();
			LevelCase Crowd;
			Crowd.Name = "A crowd of enemies for 40 s: tanks never stay inside each other";
			Crowd.Level = CrowdedLevel();
			Crowd.CrowdSeconds = 40.0f;
			AddCase(Crowd, InBuiltinCount + 5);
		}

		void BuildCases()
		{
			const TestSelection& Selection{ GState.Selection };
			const int BuiltinCount{ LevelLoader::GetBuiltinCount() };
			for (int Index = 0; Selection.bCampaign && Index < BuiltinCount; ++Index)
			{
				LevelCase CurrentLevelCase;
				CurrentLevelCase.Name = "Level " + std::to_string(Index + 1) + " (" + LevelLoader::BuiltinId(Index) + ")";
				CurrentLevelCase.bLoaded = LevelLoader::Load(LevelLoader::BuiltinId(Index), CurrentLevelCase.Level);
				// --mortal: the bot can die and lose; --no-time-limit: play on until the level is won or lost.
				CurrentLevelCase.bInvulnerable = !HasFlag("--mortal");
				CurrentLevelCase.TimeLimit = HasFlag("--no-time-limit") ? NoTimeLimitSeconds : std::max(CampaignLevelSeconds, CampaignSecondsPerEnemy * static_cast<float>(LevelLoader::GetTotalEnemies(CurrentLevelCase.Level)));
				AddCase(CurrentLevelCase, Index);
			}

			if (!Selection.bFields)
			{
				AddBenchmarkCase(BuiltinCount);
				AddSimBenchCase(BuiltinCount);
				return;
			}

			LevelCase Open;
			Open.Name = "Open field, one enemy";
			Open.Level = OpenFieldLevel();
			Open.bMustWin = true;
			AddCase(Open, BuiltinCount + 0);

			LevelCase Walls;
			Walls.Name = "A brick wall across the field, two enemies";
			Walls.Level = WallsLevel();
			Walls.bMustWin = true;
			AddCase(Walls, BuiltinCount + 1);

			LevelCase NoShells;
			NoShells.Name = "No shells: the bot wins with the machine gun";
			NoShells.Level = OpenFieldLevel();
			NoShells.bMustWin = true;
			NoShells.bStartWithoutShells = true;
			AddCase(NoShells, BuiltinCount + 2);

			LevelCase FullWall;
			FullWall.Name = "A brick wall from edge to edge: the bot does not get stuck";
			FullWall.Level = FullWallLevel();
			FullWall.bMustWin = true;
			AddCase(FullWall, BuiltinCount + 3);

			LevelCase Drive;
			Drive.Name = "Driving up while firing: the tank shoots a gap in the brick wall and gets through it";
			Drive.Level = FullWallLevel();
			Drive.bDriveThroughWall = true;
			AddCase(Drive, BuiltinCount + 4);

			LevelCase Clash;
			Clash.Name = "Bullet clash on: the bot still wins on a walled field";
			Clash.Level = WallsLevel();
			Clash.bMustWin = true;
			Clash.bBulletClash = true;
			AddCase(Clash, BuiltinCount + 6);

			AddBenchmarkCase(BuiltinCount);
		}

		float OverlapArea(const cocos2d::Rect& InFirst, const cocos2d::Rect& InSecond)
		{
			const float CurrentWidth{ std::min(InFirst.getMaxX(), InSecond.getMaxX()) - std::max(InFirst.getMinX(), InSecond.getMinX()) };
			const float CurrentHeight{ std::min(InFirst.getMaxY(), InSecond.getMaxY()) - std::max(InFirst.getMinY(), InSecond.getMinY()) };
			return CurrentWidth > 0.0f && CurrentHeight > 0.0f ? CurrentWidth * CurrentHeight : 0.0f;
		}

		float OverlapArea(const model::RectF& InFirst, const model::RectF& InSecond)
		{
			const float CurrentWidth{ std::min(InFirst.GetMaxX(), InSecond.GetMaxX()) - std::max(InFirst.GetMinX(), InSecond.GetMinX()) };
			const float CurrentHeight{ std::min(InFirst.GetMaxY(), InSecond.GetMaxY()) - std::max(InFirst.GetMinY(), InSecond.GetMinY()) };
			return CurrentWidth > 0.0f && CurrentHeight > 0.0f ? CurrentWidth * CurrentHeight : 0.0f;
		}

		// Measures how long every pair of tanks has been inside each other without a break.
		void TrackFrameTime()
		{
			// Without it the GPU's share of a frame is hidden behind the driver's queue.
			glFinish();
			const std::chrono::steady_clock::time_point Now{ std::chrono::steady_clock::now() };
			const double FrameMs{ std::chrono::duration<double, std::milli>(Now - GState.CrowdLastTick).count() };
			GState.CrowdLastTick = Now;
			++GState.CrowdFrames;
			GState.CrowdWorstFrameMs = std::max(GState.CrowdWorstFrameMs, FrameMs);
		}

		void TrackOverlaps(const float InDelta)
		{
			TArray<Vehicle*> Tanks;
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&Tanks](Vehicle& InObject)
				{
			if (!InObject.IsDestroying() && InObject.GetVisual() && tests::NodeOf(InObject)->getScene() == GState.CurrentScene)
			{
				Tanks.PushBack(&InObject);
			} });

			TMap<std::pair<const GameObjectState*, const GameObjectState*>, float> Still;
			for (size_t Index = 0; Index < Tanks.Size(); ++Index)
			{
				for (size_t InnerIndex = Index + 1; InnerIndex < Tanks.Size(); ++InnerIndex)
				{
					if (OverlapArea(Tanks[Index]->GetCollisionRect(), Tanks[InnerIndex]->GetCollisionRect()) > 1.0f)
					{
						const auto Key{ std::make_pair(static_cast<const GameObjectState*>(Tanks[Index]), static_cast<const GameObjectState*>(Tanks[InnerIndex])) };
						const float Time{ GState.Overlaps[Key] + InDelta };
						Still[Key] = Time;
						GState.WorstOverlap = std::max(GState.WorstOverlap, Time);
					}
				}
			}
			GState.Overlaps = std::move(Still);
		}

		void DriveUp(Vehicle& InPlayer)
		{
			if (GState.bCrossed)
			{
				GState.bFinished = true;
				return;
			}
			if (!InPlayer.IsRunning())
			{
				InPlayer.OnCommandReceived(GameCommand(ECommandType::MoveForward));
			}
			InPlayer.Shoot();
		}

		// Names the tests use on purpose to check the missing-resource path.
		constexpr std::string_view DeliberatelyMissing{ "no_such" };

		TestResult CheckNothingMissing()
		{
			TestResult Result;
			Result.Name = "Resources: nothing the run asked for was missing (no placeholders shown)";
			const model::ResourceStatusBook& Status{ GameContext::Get<ResourceManager>().GetStatus() };
			for (const std::string& Missing : Status.GetMissing())
			{
				if (Missing.find(DeliberatelyMissing) == std::string::npos)
				{
					Result.bPassed = false;
					Result.Failures.PushBack("missing: " + Missing);
				}
			}
			Result.Notes.PushBack(std::to_string(Status.Count(model::ResourceState::Ok)) + " resources checked ok");
			return Result;
		}

		void WriteReportAndExit()
		{
			GState.Failed += Report("Resource check", { CheckNothingMissing() }, GState.ReportText);
			if (GState.Selection.bBenchmark)
			{
				GState.ReportText += std::string("\n") + RunTileMergeBenchmark();
				const model::TileMergeSettings PickSettings;
				const model::GraphicsMeasure Measure{ view::cocos::MeasureGraphics(PickSettings) };
				char PickLine[200];
				std::snprintf(PickLine, sizeof(PickLine), "Graphics pick: cpu region %.2f ms (32 px, cached), gpu %s %.2f ms per full-map frame -> %s\n", Measure.CpuRegionMs32, Measure.bGpuWorks ? "ok" : "unavailable", Measure.GpuFrameMs, std::string(model::GetGraphicsQualityKey(model::PickGraphicsQuality(Measure, PickSettings.GetPickBudgetMs()))).c_str());
				GState.ReportText += PickLine;
				GState.ReportText += std::string("Profiler sections of this run:\n") + model::Profiler::BuildReport();
			}
			GState.ReportText += std::string("\nTOTAL: ") + (GState.Failed == 0 ? "ALL PASSED" : "FAILED") + "\n";
			std::printf("\nTOTAL: %s\n", GState.Failed == 0 ? "ALL PASSED" : "FAILED");
			std::fflush(stdout);

			std::ofstream("test_report.txt") << GState.ReportText;
			std::_Exit(GState.Failed == 0 ? 0 : 1);
		}

		// --bot=patrol (drives left and right, never fires) or --bot=rush (straight at the enemy, always firing); the default is the smart bot.
		EBotMode ReadBotMode()
		{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			const std::string_view Line(GetCommandLineA());
			if (Line.find("--bot=patrol") != std::string_view::npos)
			{
				return EBotMode::Patrol;
			}
			if (Line.find("--bot=rush") != std::string_view::npos)
			{
				return EBotMode::Rush;
			}
#endif
			return EBotMode::Smart;
		}

		int ReadMaxRunSeconds()
		{
			constexpr std::string_view Key{ "--max-time=" };
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			const std::string_view Line(GetCommandLineA());
			const size_t At{ Line.find(Key) };
			if (At != std::string_view::npos)
			{
				const int Seconds{ std::atoi(Line.data() + At + Key.size()) };
				if (Seconds > 0)
				{
					return Seconds;
				}
			}
#endif
			return DefaultMaxRunSeconds;
		}

		std::string ReadRecordFolder()
		{
			constexpr std::string_view Key{ "--record=" };
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			const std::string_view Line(GetCommandLineA());
			const size_t At{ Line.find(Key) };
			if (At != std::string_view::npos)
			{
				const size_t Begin{ At + Key.size() };
				const size_t End{ Line.find(' ', Begin) };
				const std::string Folder(Line.substr(Begin, End == std::string_view::npos ? std::string_view::npos : End - Begin));
				return std::filesystem::absolute(Folder).generic_string();
			}
#endif
			return {};
		}

		bool HasCommandLineFlag(const std::string_view InFlag)
		{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			return std::string_view(GetCommandLineA()).find(InFlag) != std::string_view::npos;
#else
			return false;
#endif
		}

		std::string CaseRecordFolder()
		{
			return GState.RecordFolder + "/case_" + std::to_string(GState.Index) + "/";
		}

		std::string CaseVideoPath()
		{
			return GState.RecordFolder + "/case_" + std::to_string(GState.Index) + ".mp4";
		}

		// Renders the scene offscreen and pipes the pixels to the video sink; false when there is no sink, so the caller saves a picture.
		bool CaptureVideoFrame()
		{
			if (GState.bSinkTried && !GState.Sink)
			{
				return false;
			}
			TArray<std::uint8_t> Pixels;
			int Width{ 0 };
			int Height{ 0 };
			if (!view::cocos::CocosFrameCapture::Capture(GState.CurrentScene, Pixels, Width, Height))
			{
				return false;
			}
			if (!GState.bSinkTried)
			{
				GState.bSinkTried = true;
				auto Candidate{ std::make_unique<FfmpegFrameSink>() };
				cocos2d::FileUtils::getInstance()->createDirectory(GState.RecordFolder);
				GState.SinkPath = CaseVideoPath();
				if (Candidate->Open(GState.SinkPath, Width, Height, RecordFramesPerSecond))
				{
					GState.Sink = std::move(Candidate);
				}
			}
			if (!GState.Sink)
			{
				return false;
			}
			++GState.RecordFrame;
			return GState.Sink->PushFrame(Pixels.GetData());
		}

		void CaptureRecordFrame()
		{
			if (GState.RecordFrame >= MaxRecordFrames)
			{
				return;
			}
			if (CaptureVideoFrame())
			{
				return;
			}
			auto Files{ cocos2d::FileUtils::getInstance() };
			Files->createDirectory(GState.RecordFolder);
			Files->createDirectory(CaseRecordFolder());
			GState.bCapturePending = true;
			cocos2d::utils::captureScreen([](bool, const std::string&)
				{ GState.bCapturePending = false; },
				CaseRecordFolder() + cocos2d::StringUtils::format("frame_%04d.png", GState.RecordFrame++));
		}

		// A separate thread: the main thread may be the one that hangs.
		void StartWatchdog()
		{
			const int Seconds{ ReadMaxRunSeconds() };
			std::thread([Seconds]()
				{
			std::this_thread::sleep_for(std::chrono::seconds(Seconds));
			const std::string Message{ "TIMEOUT: the test run took longer than " + std::to_string(Seconds) + " seconds and was stopped\n" };
			std::fputs(Message.c_str(), stdout);
			std::fflush(stdout);
			std::ofstream("test_report.txt") << Message;
			std::_Exit(TimeoutExitCode); })
				.detach();
		}

		void StopFixedSteps()
		{
			auto Director{ cocos2d::Director::getInstance() };
			if (GState.Stepper)
			{
				Director->getEventDispatcher()->removeEventListener(GState.Stepper);
				GState.Stepper = nullptr;
			}
			Director->getScheduler()->setTimeScale(1.0f);
		}

		// Runs outside the scheduler's own update (after the frame is drawn), so the scheduler is not re-entered.
		void AdvanceFixedSteps()
		{
			auto Scheduler{ cocos2d::Director::getInstance()->getScheduler() };
			const auto Start{ std::chrono::steady_clock::now() };
			if (!GState.RecordFolder.empty() && GState.CurrentScene)
			{
				if (GState.bCapturePending)
				{
					return;
				}
				Scheduler->setTimeScale(1.0f);
				for (int Index = 0; Index < RecordStepsPerFrame; ++Index)
				{
					Scheduler->update(FixedStep);
				}
				Scheduler->setTimeScale(0.0f);
				CaptureRecordFrame();
				return;
			}
			Scheduler->setTimeScale(1.0f);
			const bool bFast{ GState.FastSpeed > 0.0f };
			// "--steps-per-frame=N": exactly N fixed steps per drawn frame, whatever the machine does: the per-frame work of the engine
			// (deferred removals, actions) then falls on the same step every run, so a level plays out identically.
			static const int ExactSteps = std::atoi(ReadArgumentValue("--steps-per-frame=").c_str());
			view::cocos::CocosClockDriver::bUnlimitedBudget = ExactSteps > 0;
			const int StepLimit{ ExactSteps > 0 ? ExactSteps : bFast ? std::max(1, static_cast<int>(GState.FastSpeed * cocos2d::Director::getInstance()->getDeltaTime() / FixedStep + 0.5f))
																	 : MaxStepsPerFrame };
			const auto Budget{ bFast ? 4 * StepBudget : StepBudget };
			for (int Index = 0; Index < StepLimit && GState.Stepper && !GState.bSimBenchPending; ++Index)
			{
				Scheduler->update(FixedStep);
				if (ExactSteps <= 0 && std::chrono::steady_clock::now() - Start > Budget)
				{
					break;
				}
			}
			// The engine's own update of the next frame then moves nothing: only the fixed steps advance the game.
			Scheduler->setTimeScale(GState.Stepper ? 0.0f : 1.0f);
			GState.CrowdStepMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
		}

		void RunAudioThenExit()
		{
			if (!GState.Selection.bAudio)
			{
				WriteReportAndExit();
				return;
			}
			RunAudioTests([](const TArray<TestResult>& InResults)
				{
			GState.Failed += Report("Audio tests (devices and formats)", InResults, GState.ReportText);
			WriteReportAndExit(); });
		}

		void FinishAll()
		{
			cocos2d::Director::getInstance()->getScheduler()->unschedule("LEVEL_TESTS", &GState.Token);
			StopFixedSteps();
			if (GState.Selection.HasLevelCases())
			{
				GState.Failed += Report("Level tests (bot plays)", GState.Results, GState.ReportText);
			}
			if (!GState.Selection.bMenu && !GState.Selection.bEditor)
			{
				RunAudioThenExit();
				return;
			}

			const bool bEditorOnly{ !GState.Selection.bMenu };
			RunMenuTests([bEditorOnly](const TArray<TestResult>& InResults)
				{
			GState.Failed += Report(bEditorOnly ? "Editor tests" : "Menu tests (screens and buttons)", InResults, GState.ReportText);
			RunAudioThenExit(); }, bEditorOnly);
		}

		// The tests save a profile and a custom level: keep them away from the player's real ones.
		void UseTemporaryWritableFolder()
		{
			auto Files{ cocos2d::FileUtils::getInstance() };
			std::string CurrentFolder{ Files->getWritablePath() + "test_run/" };
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			char TempPath[MAX_PATH] = "";
			// GetTempPathA returns the CurrentFolder with a trailing backslash, or 0 on failure.
			if (GetTempPathA(MAX_PATH, TempPath) > 0)
			{
				CurrentFolder = std::string(TempPath) + "TanksCloneTests\\";
			}
#endif
			Files->removeDirectory(CurrentFolder);
			Files->createDirectory(CurrentFolder);
			Files->setWritablePath(CurrentFolder);
		}

		void RecordCase(const LevelCase& InCase, view::cocos::GameScene* const InScene, const bool bInTimedOut)
		{
			view::cocos::SetHeadlessVisuals(false);
			TestResult Result;
			Result.Name = InCase.Name;

			if (!InCase.bLoaded)
			{
				Result.Failures.PushBack("the level does not load");
			}
			else if (!InScene)
			{
				Result.Failures.PushBack("the scene could not be created");
			}
			else
			{
				if (InCase.bDriveThroughWall)
				{
					Result.Notes.PushBack(GState.bCrossed ? "got through the wall" : "did not get through the wall");
					if (!GState.bCrossed)
					{
						Result.Failures.PushBack("the tank never got past the wall");
					}
					Result.bPassed = Result.Failures.IsEmpty();
					GState.Results.PushBack(Result);
					return;
				}

				if (InCase.SimSteps > 0)
				{
					Result.Notes.PushBack(GState.SimBenchLine);
					if (!GState.SimMemoryLine.empty())
					{
						Result.Notes.PushBack(GState.SimMemoryLine);
					}
					if (GState.SimLiveGrowthBytes > SimBenchMaxLiveGrowthBytes)
					{
						Result.Failures.PushBack("live heap kept growing during the simulation");
					}
					Result.bPassed = Result.Failures.IsEmpty();
					GState.Results.PushBack(Result);
					return;
				}

				if (InCase.CrowdSeconds > 0.0f)
				{
					const std::string Line{ cocos2d::StringUtils::format("%.0f s, %d enemies appeared, %d destroyed; longest overlap of two tanks: %.2f s",
						InScene->GetElapsed(), InScene->GetSpawner() ? InScene->GetSpawner()->GetSpawned() : 0,
						InScene->GetSession().Kills, GState.WorstOverlap) };
					Result.Notes.PushBack(Line);
					if (GState.CrowdFrames > 0)
					{
						const double TotalMs{ std::chrono::duration<double, std::milli>(GState.CrowdLastTick - GState.CrowdStartTime).count() };
						const double AverageMs{ TotalMs / GState.CrowdFrames };
						Result.Notes.PushBack(cocos2d::StringUtils::format("speed: %d frames in %.0f ms; average %.3f ms per frame (%.0f ms per 1000 frames, %.0f fps), worst frame %.2f ms",
							GState.CrowdFrames, TotalMs, AverageMs, AverageMs * 1000.0, 1000.0 / std::max(AverageMs, 0.0001), GState.CrowdWorstFrameMs));
						Result.Notes.PushBack(cocos2d::StringUtils::format("split: %.3f ms per frame in fixed steps, %.3f ms drawing, engine and buffer swap (GPU finished)",
							GState.CrowdStepMs / GState.CrowdFrames, (TotalMs - GState.CrowdStepMs) / GState.CrowdFrames));
					}
					if (AllocationCounter::IsEnabled())
					{
						const AllocationCounter::Snapshot End{ AllocationCounter::Capture() };
						const float Seconds{ std::max(InScene->GetElapsed(), 0.001f) };
						const std::uint64_t Allocs{ End.Allocations - GState.CrowdAllocStart.Allocations };
						const std::uint64_t Bytes{ End.AllocatedBytes - GState.CrowdAllocStart.AllocatedBytes };
						const std::string MemoryLine{ cocos2d::StringUtils::format("heap: %llu allocations (%.0f per s), %.1f MB allocated, peak live %.1f MB; peak stack %.0f KB",
							static_cast<unsigned long long>(Allocs), static_cast<double>(Allocs) / Seconds,
							static_cast<double>(Bytes) / 1048576.0, static_cast<double>(End.PeakLiveBytes) / 1048576.0,
							static_cast<double>(AllocationCounter::GetPeakStackBytes()) / 1024.0) };
						Result.Notes.PushBack(MemoryLine);
					}
					if (GState.WorstOverlap > MaxOverlapSeconds)
					{
						Result.Failures.PushBack("two tanks stayed inside each other");
					}
					Result.bPassed = Result.Failures.IsEmpty();
					GState.Results.PushBack(Result);
					return;
				}

				const model::GameSession& CurrentSession{ InScene->GetSession() };
				const int CurrentSpawned{ InScene->GetSpawner() ? InScene->GetSpawner()->GetSpawned() : 0 };
				const char* Outcome{ bInTimedOut ? "TIMEOUT" : (InScene->WasWon() ? "WON" : "LOST") };

				const std::string Line{ cocos2d::StringUtils::format("%s in %.0f s: killed %d/%d, %d enemies appeared, wave %d/%d, drops %d (picked %d)",
					Outcome, InScene->GetElapsed(), CurrentSession.Kills, CurrentSession.TotalEnemies, CurrentSpawned, CurrentSession.WaveNumber, CurrentSession.WaveCount, CurrentSession.Drops, CurrentSession.DropsPicked) };
				Result.Notes.PushBack(Line);
				if (InScene->GetBot())
				{
					Result.Notes.PushBack(cocos2d::StringUtils::format("player took %d damage in %d hits", InScene->GetBot()->GetDamageTaken(), InScene->GetBot()->GetHitsTaken()));
				}
				if (InScene->GetBot() && CurrentSession.Kills > 0)
				{
					Result.Notes.PushBack(cocos2d::StringUtils::format("bot fired %d shots, %.1f per kill", InScene->GetBot()->GetShotsFired(), static_cast<float>(InScene->GetBot()->GetShotsFired()) / CurrentSession.Kills));
				}

				if (CurrentSpawned == 0)
				{
					Result.Failures.PushBack("no enemy ever appeared: the spawners do not work");
				}
				if (!bInTimedOut && InScene->WasWon() && CurrentSession.Defeated != CurrentSession.TotalEnemies)
				{
					Result.Failures.PushBack("won, but not all enemies were destroyed");
				}
				if (InCase.bMustWin && !(InScene->IsFinished() && InScene->WasWon()))
				{
					Result.Failures.PushBack(std::string("the bot was expected to win, but the result is ") + Outcome);
				}
				if (bInTimedOut)
				{
					Result.Notes.PushBack("not finished in time (the bot may simply be too weak for this level)");
				}
				if (InCase.bStartWithoutShells && !(InScene->GetBot() && InScene->GetBot()->HasUsedFreeWeapon()))
				{
					Result.Failures.PushBack("the bot never switched to the machine gun");
				}
			}

			Result.bPassed = Result.Failures.IsEmpty();
			if (!GState.RecordFolder.empty() && GState.RecordFrame > 0)
			{
				const bool bKeep{ !Result.bPassed || GState.bRecordPassed };
				if (GState.Sink)
				{
					GState.Sink->Close(bKeep);
					GState.Sink.reset();
					if (bKeep)
					{
						Result.Notes.PushBack("recorded video: " + GState.SinkPath);
					}
				}
				else if (bKeep)
				{
					Result.Notes.PushBack("recorded frames: " + CaseRecordFolder());
				}
				else
				{
					cocos2d::FileUtils::getInstance()->removeDirectory(CaseRecordFolder());
				}
			}
			GState.bSinkTried = false;
			GState.RecordFrame = 0;
			GState.Results.PushBack(Result);
		}

		void Step()
		{
			if (!GState.CurrentScene)
			{
				if (GState.Index >= GState.Cases.Size())
				{
					FinishAll();
					return;
				}

				const LevelCase& CurrentLevelCase{ GState.Cases[GState.Index] };
				if (!CurrentLevelCase.bLoaded)
				{
					RecordCase(CurrentLevelCase, nullptr, false);
					++GState.Index;
					return;
				}

				model::GameRandom().SetSeed(GState.Cases[GState.Index].Seed);
				view::cocos::SetHeadlessVisuals(CurrentLevelCase.SimSteps > 0 || HasCommandLineArgument("--headless-visuals"));
				auto RunScene{ CheckedCast<view::cocos::GameScene>(view::cocos::GameScene::CreateForTest(CurrentLevelCase.Level, !CurrentLevelCase.bDriveThroughWall)) };
				if (!RunScene)
				{
					RecordCase(CurrentLevelCase, nullptr, false);
					++GState.Index;
					return;
				}

				RunScene->SetBotMode(ReadBotMode());
				GState.CurrentScene = RunScene;
				GState.bFinished = false;
				GState.bCrossed = false;
				GState.bPrepared = false;
				GState.Overlaps.Clear();
				GState.WorstOverlap = 0.0f;
				GState.LastElapsed = 0.0f;
				RunScene->OnFinished = [](const bool bInWon)
				{ GState.bFinished = true; GState.bWon = bInWon; };
				cocos2d::Director::getInstance()->replaceScene(RunScene);
				return;
			}

			if (Vehicle* Player = FindPlayerTank())
			{
				if (!GState.bPrepared)
				{
					GState.bPrepared = true;
					Player->SetBulletClash(GState.Cases[GState.Index].bBulletClash);
					if (GState.Cases[GState.Index].bStartWithoutShells)
					{
						Player->SetAmmo(0);
					}
					if (GState.Cases[GState.Index].bInvulnerable)
					{
						// Its own id: the bot's shield skill restarts a buff with the same id as a timed one.
						Player->SetCheatInvulnerable(true);
					}
					if (GState.Cases[GState.Index].CrowdSeconds > 0.0f)
					{
						Player->SetCheatInvulnerable(true);
						AllocationCounter::ResetPeak();
						GState.CrowdAllocStart = AllocationCounter::Capture();
						GState.CrowdStartTime = std::chrono::steady_clock::now();
						GState.CrowdLastTick = GState.CrowdStartTime;
						GState.CrowdFrames = 0;
						GState.CrowdWorstFrameMs = 0.0;
						GState.CrowdStepMs = 0.0;
					}
				}
				if (Player->GetVisual() && view::cocos::ToCocos(Player->GetPosition()).y > WallLineY() + TileSize / 2)
				{
					GState.bCrossed = true;
				}
				if (GState.Cases[GState.Index].bDriveThroughWall)
				{
					DriveUp(*Player);
				}
			}

			if (GState.Cases[GState.Index].SimSteps > 0 && GState.bPrepared && !GState.bFinished && !GState.bSimBenchPending)
			{
				GState.bSimBenchPending = true;
				ListenForSimBench();
			}

			const float CurrentCrowdSeconds{ GState.Cases[GState.Index].CrowdSeconds };
			if (CurrentCrowdSeconds > 0.0f)
			{
				TrackOverlaps(GState.CurrentScene->GetElapsed() - GState.LastElapsed);
				TrackFrameTime();
				if (GState.CurrentScene->GetElapsed() >= CurrentCrowdSeconds)
				{
					GState.bFinished = true;
				}
			}
			GState.LastElapsed = GState.CurrentScene->GetElapsed();

			const bool bTimedOut{ GState.CurrentScene->GetElapsed() > GState.Cases[GState.Index].TimeLimit };
			if ((GState.bFinished || bTimedOut) && !GState.bCapturePending)
			{
				RecordCase(GState.Cases[GState.Index], GState.CurrentScene, bTimedOut && !GState.bFinished);
				GState.CurrentScene = nullptr;
				++GState.Index;
			}
		}

		void StartLevelTests()
		{
			BuildCases();
			GState.RecordFolder = ReadRecordFolder();
			GState.bRecordPassed = HasCommandLineFlag("--record-all");
			auto Director{ cocos2d::Director::getInstance() };
			// "--test-speed=<1..4>": the cases play in the engine's own frames at that speed (to watch them) instead of fixed steps.
			// A background run (no window to watch) plays as fast as it can by default.
			const std::string SpeedText{ ReadArgumentValue("--test-speed=") };
			const float WatchSpeed{ std::clamp(SpeedText.empty() ? (HasCommandLineFlag("--background") ? DefaultBackgroundSpeed : 0.0f) : static_cast<float>(std::atof(SpeedText.c_str())), 0.0f, 500.0f) };
			GState.FastSpeed = WatchSpeed > 4.0f ? WatchSpeed : 0.0f;
			if (WatchSpeed > 0.0f && WatchSpeed <= 4.0f)
			{
				Director->getScheduler()->setTimeScale(WatchSpeed);
				Director->getScheduler()->schedule([](float)
					{ Step(); }, &GState.Token,
					0.0f, CC_REPEAT_FOREVER, 0.0f, false, "LEVEL_TESTS");
				return;
			}
			Director->getScheduler()->setTimeScale(0.0f);
			GState.Stepper = Director->getEventDispatcher()->addCustomEventListener(cocos2d::Director::EVENT_AFTER_DRAW,
				[](cocos2d::EventCustom*)
				{ AdvanceFixedSteps(); });
			Director->getScheduler()->schedule([](float)
				{ Step(); }, &GState.Token,
				0.0f, CC_REPEAT_FOREVER, 0.0f, false, "LEVEL_TESTS");
		}

		// The first scene: runs the unit tests (objects need a running scene), then hands over to the level tests.
		class UnitTestScene : public cocos2d::Scene
		{
		public:
			CREATE_FUNC(UnitTestScene);

			void onEnter() override
			{
				cocos2d::Scene::onEnter();
				LoadGameData(true);
				auto CurrentSandbox{ cocos2d::Node::create() };
				addChild(CurrentSandbox);

				if (GState.Selection.bUnit)
				{
					const ResourceHolder EnemyAtlases(GameContext::Get<ResourceManifest>().GetEnemyAtlases());
					model::GameRandom().SetSeed(UnitTestSeed);
					const TestSuite Suite{ CreateUnitTests() };
					GState.Failed += Report("Unit tests", RunInSandbox(Suite, CurrentSandbox), GState.ReportText);
				}
				if (GState.Selection.bUnit)
				{
					model::GameRandom().SetSeed(UnitTestSeed);
					const TestSuite Suite{ CreateHeadlessTests() };
					GState.Failed += Report("Unit Headless tests", Suite.Run(), GState.ReportText);
				}
				if (GState.Selection.bCrash)
				{
					GState.Failed += Report("Crash tests (expected crashes in child processes)", RunCrashTests(), GState.ReportText);
				}

				runAction(cocos2d::Sequence::create(
					cocos2d::DelayTime::create(0.1f),
					cocos2d::CallFunc::create([]()
						{ StartLevelTests(); }),
					nullptr));
			}
		};
	}

	bool HasCommandLineArgument(std::string_view InArgument)
	{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
		return std::string_view(GetCommandLineA()).find(InArgument) != std::string_view::npos;
#else
		return false;
#endif
	}

	bool IsTestMode()
	{
		if (!bHasDebugTools)
		{
			return false;
		}
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
		if (std::strstr(GetCommandLineA(), "--test"))
		{
			return true;
		}
#endif
		return std::getenv("TANKS_TEST") != nullptr;
	}

	bool IsBackgroundMode()
	{
		return bHasDebugTools && HasCommandLineArgument("--background");
	}

	void UseTemporaryProfile()
	{
		UseTemporaryWritableFolder();
	}

	void RunAutomaticTests()
	{
		UseTemporaryWritableFolder();
		StartWatchdog();
		CrashReporter::SetPrefixText(&GState.ReportText);
		CrashReporter::SetExtraReportFile("test_report.txt");
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
		GState.Selection = TestSelection::Parse(GetCommandLineA());
#endif
		if (GState.Selection.IsEmpty())
		{
			GState.Selection = TestSelection::Parse("--test");
		}
		if (!GState.Selection.bValid)
		{
			++GState.Failed;
			GState.ReportText += "Unknown --test mode: use unit, menu, editor, audio, benchmark, simbench, campaign, crash or full; running the short set.\n";
		}
		cocos2d::Director::getInstance()->runWithScene(UnitTestScene::create());
	}

} // namespace tests
} // namespace game
