#include "tests/SimRunner.h"

#include <chrono>
#include <deque>
#include <filesystem>
#include <thread>
#include <unordered_map>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "cocos2d.h"

#include <windows.h>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/objects/Bullet.h"
#include "game/objects/GameObject.h"
#include "game/objects/PhysicsObject.h"
#include "tests/CollisionView.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "game/ResourceManifest.h"
#include "game/components/Buff.h"
#include "game/headless/ManualInput.h"
#include "game/headless/NullView.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/LevelLoader.h"
#include "game/level/LevelRunner.h"
#include "model/base/Log.h"
#include "model/base/Random.h"
#include "services/ConfigRefs.h"
#include "services/AudioManager.h"
#include "services/DifficultyManager.h"
#include "services/InputManager.h"
#include "services/LevelLegendManager.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "services/UpgradeManager.h"
#include "platform/FileLogSink.h"
#include "ports/ILogSink.h"
#include "tests/TestRunner.h"

namespace game::tests
{
namespace
{
	std::string ArgumentValue(const std::string_view InName)
	{
		const std::string Line{ GetCommandLineA() };
		const size_t At{ Line.find(InName) };
		if (At == std::string::npos)
		{
			return {};
		}
		const size_t ValueAt{ At + InName.size() };
		if (ValueAt >= Line.size() || Line[ValueAt] != '=')
		{
			return {};
		}
		const size_t End{ Line.find(' ', ValueAt) };
		return Line.substr(ValueAt + 1, End == std::string::npos ? std::string::npos : End - ValueAt - 1);
	}

	bool GbLive{ false };

	/** Keeps the last log lines for the live screen and passes every line on to the real sink. */
	class RecentLogSink : public ports::ILogSink
	{
	public:
		explicit RecentLogSink(ports::ILogSink* const InNext)
			: Next(InNext)
		{
		}

		void Write(const model::ELogLevel InLevel, const std::string_view InText) override
		{
			Recent.emplace_back(InText);
			if (Recent.size() > MaxLines)
			{
				Recent.pop_front();
			}
			if (Next)
			{
				Next->Write(InLevel, InText);
			}
		}

		void Flush() override
		{
			if (Next)
			{
				Next->Flush();
			}
		}

		ports::ILogSink* GetNext() const { return Next; }
		const std::deque<std::string>& GetRecent() const { return Recent; }

	private:
		static constexpr size_t MaxLines = 14;
		ports::ILogSink* Next;
		std::deque<std::string> Recent;
	};

	/** One screen: home, the map with its legend, then the latest log lines, and clear what is left of the old one. */
	void DrawLiveScreen(const LevelRunner& InRunner, const RecentLogSink& InLog, const int InLevel, const double InWall, const float InSeconds)
	{
		std::string Screen{ "\x1b[H" };
		char Header[160];
		std::snprintf(Header, sizeof(Header), "level %d  %.0f s played  %.1fx real time", InLevel, InSeconds, InWall > 0.0 ? InSeconds / InWall : 0.0);
		Screen += std::string(Header) + "\n" + InRunner.DescribeMap(' ', 3) + "\n--- log ---\n";
		for (const std::string& Line : InLog.GetRecent())
		{
			Screen += Line.substr(0, 150) + "\n";
		}
		// Every line clears what the previous screen left behind its end, then everything below.
		std::string Cleared;
		for (const char Letter : Screen)
		{
			if (Letter == '\n')
			{
				Cleared += "\x1b[K";
			}
			Cleared += Letter;
		}
		Cleared += "\x1b[J";
		std::fputs(Cleared.c_str(), stdout);
		std::fflush(stdout);
	}

	void Say(const std::string& InLine)
	{
		if (!GbLive)
		{
			std::printf("%s"
						"\n",
				InLine.c_str());
			std::fflush(stdout);
		}
		model::Log::Info("sim: %s", InLine.c_str());
	}

	void OpenConsole()
	{
		// Started with its output piped to a file or a tool (the tuner): keep that pipe, a console would swallow the text.
		const DWORD OutType{ GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) };
		if (OutType == FILE_TYPE_PIPE || OutType == FILE_TYPE_DISK)
		{
			return;
		}
		if (AllocConsole() || GetConsoleWindow())
		{
			FILE* Unused{ nullptr };
			freopen_s(&Unused, "CONOUT$", "w", stdout);
			freopen_s(&Unused, "CONOUT$", "w", stderr);
		}
	}

	void LoadDataWithoutEngine()
	{
		GameContext::Get<ConfigReader>().ReadObjectConfigs(ConfigsFolder.ToString());
		GameContext::Get<ConfigReader>().SetNameResolver([](const std::string_view InName)
			{ return config_refs::ResolveName(InName); });
		GameContext::Get<StringsManager>().Init();
		GameContext::Get<BuffCatalog>().Init();
		GameContext::Get<EnemyCatalog>().Init();
		GameContext::Get<DifficultyManager>().Init();
		GameContext::Get<LevelLegendManager>().Init();
		GameContext::Get<UpgradeManager>().Init();
		GameContext::Get<InputManager>().Init();
		GameContext::Get<ProfileManager>().GetOwner().ResetToDefaults();
		const std::string Difficulty{ ArgumentValue("--sim-difficulty") };
		if (!Difficulty.empty())
		{
			GameContext::Get<ProfileManager>().GetOwner().Difficulty = Difficulty;
		}
		// No window and no speakers: nothing may start a sound.
		GameContext::Get<ProfileManager>().GetSettings().bSoundEnabled = false;
		GameContext::Get<AudioManager>().SetEnabled(false);
	}

	/** Health the enemies lost and the player kept, sampled every step: the tuner scores a run by them. */
	struct HealthMeter
	{
		std::unordered_map<const Vehicle*, int> Enemies;
		int Dealt{ 0 };
		int PlayerLeft{ 0 };
		int PlayerMax{ 0 };

		void Sample()
		{
			std::unordered_map<const Vehicle*, int> Seen;
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([this, &Seen](Vehicle& InVehicle)
				{
				if (InVehicle.GetTeam() == ETeam::Enemy)
				{
					const int Health{ std::max(0, InVehicle.GetHealth()) };
					const auto Before{ Enemies.find(&InVehicle) };
					Dealt += Before != Enemies.end() ? std::max(0, Before->second - Health) : 0;
					Seen[&InVehicle] = Health;
				} });
			// An enemy that is gone was destroyed with what it had left.
			for (const auto& [Gone, Health] : Enemies)
			{
				Dealt += Seen.count(Gone) == 0 ? Health : 0;
			}
			Enemies = std::move(Seen);
			const Vehicle* const Player{ GameContext::GetPlayer() };
			PlayerLeft = Player ? std::max(0, Player->GetHealth()) : 0;
			PlayerMax = Player ? Player->GetMaxHealth() : PlayerMax;
		}
	};

	void DestroyAllObjects()
	{
		TArray<FGameObjectHandle> Left;
		GameContext::Get<ObjectsFactory>().FindObjectIf([&Left](const FGameObjectHandle& InObject)
			{
				Left.PushBack(InObject);
				return false; });
		for (FGameObjectHandle& Object : Left)
		{
			if (Object)
			{
				Object->Destroy();
			}
		}
		headless::NullObjectVisual::FlushPendingDetaches();
	}

	/** Plays one level under the collision window; the steps run on the window's thread, one real-time share at a time. */
	int ShowLevelCollisions(headless::NullViewFactory& InViews, const int InLevelIndex, const float InSpeed, const bool bInBot)
	{
		LevelData Level;
		if (!LevelLoader::Load(LevelLoader::BuiltinId(InLevelIndex), Level))
		{
			Say("level " + std::to_string(InLevelIndex + 1) + ": does not load");
			return 1;
		}
		LevelRunner Runner;
		const ResourceManifest Manifest;
		// A level played by hand is recorded in the game's own folder: the game lists it and plays it back (a bot's run only with --sim-record).
		const bool bRecord{ !bInBot || std::strstr(GetCommandLineA(), "--sim-record") != nullptr };
		if (bRecord)
		{
			const std::string Writable{ cocos2d::FileUtils::getInstance()->getWritablePath() + "replays" };
			Runner.SetLevelIndex(InLevelIndex);
			Runner.StartRecording(0, std::filesystem::path(reinterpret_cast<const char8_t*>(Writable.c_str())));
		}
		// --sim-seed=N replays one game; recording keeps its own seed.
		const std::string SeedText{ ArgumentValue("--sim-seed") };
		if (!SeedText.empty() && !bRecord)
		{
			model::GameRandom().SetSeed(static_cast<std::uint64_t>(std::atoll(SeedText.c_str())));
		}
		if (!Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), InViews.GetLayer(), bInBot))
		{
			Say("level " + std::to_string(InLevelIndex + 1) + ": does not start");
			DestroyAllObjects();
			return 1;
		}
		float Owed{ 0.0f };
		float Seconds{ 0.0f };
		// Without the bot the keys of the window drive the player, through the same bindings as the game's keyboard.
		headless::ManualInputSource Keys;
		model::InputContextStack::ContextId Context{ 0 };
		if (!bInBot)
		{
			GameContext::Get().SetInputSource(&Keys);
			GameContext::Get<InputManager>().AttachSource();
			Context = GameContext::Get<InputManager>().PushContext(model::InputContext::Gameplay);
		}
		const auto OnKey = [&Keys](const CollisionKey InKey, const bool bInPressed)
		{
			static const model::Key Mapped[] = { model::Key::Up, model::Key::Down, model::Key::Left, model::Key::Right, model::Key::W, model::Key::A, model::Key::S, model::Key::D, model::Key::Space,
				model::Key::Q, model::Key::E, model::Key::Tab, model::Key::Shift, model::Key::Digit1, model::Key::Digit2, model::Key::Digit3 };
			Keys.Send(Mapped[static_cast<int>(InKey)], bInPressed);
		};
		ShowCollisions(1000, 800, [&](const float InReal, CollisionFrame& OutFrame)
			{
				Owed += InReal * InSpeed;
				while (Owed >= 1.0f / 60.0f && !Runner.IsFinished())
				{
					Runner.Step(1.0f / 60.0f);
					Owed -= 1.0f / 60.0f;
					Seconds += 1.0f / 60.0f;
				}
				OutFrame.FieldWidth = Runner.GetPlayfield().Size.X;
				OutFrame.FieldHeight = Runner.GetPlayfield().Size.Y;
				char Title[200];
				std::snprintf(Title, sizeof(Title), "level %d  %.1f s  kills %d of %d  %s  (dark outline: picture, box: collision)%s", InLevelIndex + 1, Seconds, Runner.GetSession().Kills, Runner.GetSession().TotalEnemies, Runner.IsFinished() ? (Runner.WasWon() ? "WON" : "LOST") : "", bRecord ? "  REC" : "");
				OutFrame.Title = SeedText.empty() ? std::string(Title) : "seed " + SeedText + "  " + Title;
				OutFrame.Path.clear();
				const Vehicle* const Driven{ GameContext::GetPlayer() };
				if (Runner.GetBot() && Driven && Driven->IsInWorld() && !Runner.GetBot()->GetFollowedPath().IsEmpty())
				{
					OutFrame.Path.emplace_back(Driven->GetPosition().X, Driven->GetPosition().Y);
					for (const model::GridCell& Cell : Runner.GetBot()->GetFollowedPath())
					{
						OutFrame.Path.emplace_back((Cell.X + 0.5f) * TileSize, (Cell.Y + 0.5f) * TileSize);
					}
				}
				OutFrame.Shapes.clear();
				GameContext::Get<ObjectsFactory>().ForEachObject(EObjectType::Undefined, [&](const FGameObjectHandle& InObject)
					{
						const auto Body{ ObjectCast<PhysicsObject>(InObject) };
						if (!Body || Body->IsDestroying())
						{
							return;
						}
						CollisionShape Shape;
						switch (Body->GetType())
						{
						case EObjectType::Wall:
							Shape.Type = CollisionShape::Kind::Wall;
							Shape.bUnbreakable = !Body->IsDestroyable();
							break;
						case EObjectType::Pickup:
							Shape.Type = CollisionShape::Kind::Pickup;
							break;
						case EObjectType::Bullet:
							Shape.Type = CollisionShape::Kind::Shell;
							break;
						case EObjectType::Vehicle:
							Shape.Type = Body->GetTeam() == ETeam::Player ? CollisionShape::Kind::Player : CollisionShape::Kind::Enemy;
							break;
						default:
							return;
						}
						const model::RectF Box{ Body->GetCollisionRect() };
						Shape.X = Box.Origin.X;
						Shape.Y = Box.Origin.Y;
						Shape.Width = Box.Size.X;
						Shape.Height = Box.Size.Y;
						Shape.CenterX = Body->GetPosition().X;
						Shape.CenterY = Body->GetPosition().Y;
						if (Body->GetVisual())
						{
							Shape.PictureWidth = Body->GetVisual()->GetSize().X * std::abs(Body->GetVisual()->GetScale().X);
							Shape.PictureHeight = Body->GetVisual()->GetSize().Y * std::abs(Body->GetVisual()->GetScale().Y);
						}
						if (const auto Standing = ObjectCast<Wall>(InObject))
						{
							const model::CellGrid& Mask{ Standing->GetMask() };
							Shape.CellsPerSide = Mask.GetCellsPerSide();
							for (int Row = 0; Row < Shape.CellsPerSide; ++Row)
							{
								for (int Column = 0; Column < Shape.CellsPerSide; ++Column)
								{
									Shape.Cells.push_back(Mask.IsSolid(Column, Row) ? 1 : 0);
								}
							}
						}
						if (const auto Shell = ObjectCast<Bullet>(InObject))
						{
							Shape.bOverWalls = Shell->IsLobbed();
							Shape.Label = Shell->IsLobbed() ? "LOB" : "";
						}
						if (const auto Tank = ObjectCast<Vehicle>(InObject))
						{
							const auto Name{ Tank->GetName() };
							Shape.Label = std::string(Name.View());
							if (Shape.Label.starts_with("ENEMY_"))
							{
								Shape.Label.erase(0, 6);
							}
							// The turn as the picture shows it, rounded to 15 degrees: the way it faces now, not the way it will.
							const float Angle{ std::round(Tank->GetRotation() / 15.0f) * 15.0f * 3.14159265f / 180.0f };
							Shape.FacingX = std::sin(Angle);
							Shape.FacingY = std::cos(Angle);
							Shape.bTurning = Tank->IsTurning();
						}
						OutFrame.Shapes.push_back(Shape); });
				return true; }, bInBot ? std::function<void(CollisionKey, bool)>() : std::function<void(CollisionKey, bool)>(OnKey));
		if (bRecord)
		{
			if (!Runner.IsFinished())
			{
				Runner.StopRecording();
			}
			Say(Runner.GetRecordingPath().empty() ? std::string("the recording was not saved") : "recording saved: " + Runner.GetRecordingPath().string());
		}
		if (!bInBot)
		{
			GameContext::Get<InputManager>().RemoveContext(Context);
			GameContext::Get().SetInputSource(nullptr);
			GameContext::Get<InputManager>().AttachSource();
		}
		DestroyAllObjects();
		return 0;
	}
} // namespace

bool IsSimulationMode()
{
	return std::strstr(GetCommandLineA(), "--sim") != nullptr;
}

int RunSimulationNoWindow()
{
	OpenConsole();
	char Path[MAX_PATH] = "";
	GetModuleFileNameA(nullptr, Path, MAX_PATH);
	std::string Folder{ Path };
	Folder = Folder.substr(0, Folder.find_last_of("\\/") + 1);
	cocos2d::FileUtils::getInstance()->setDefaultResourceRootPath(Folder + "Resources\\");

	GameContext::Get().Initialize();
	LoadDataWithoutEngine();

	headless::NullViewFactory Views(TileSize);
	GameContext::Get<ObjectsFactory>().SetViewFactory(Views);

	const std::string Which{ ArgumentValue("--sim") };
	const std::string SecondsText{ ArgumentValue("--sim-seconds") };
	const float Limit{ SecondsText.empty() ? 120.0f : static_cast<float>(std::atof(SecondsText.c_str())) };
	const bool bMaps{ std::strstr(GetCommandLineA(), "--sim-map") != nullptr };
	const std::string SpeedText{ ArgumentValue("--sim-live") };
	const bool bLive{ std::strstr(GetCommandLineA(), "--sim-live") != nullptr };
	const float Speed{ SpeedText.empty() ? 1.0f : std::max(0.1f, static_cast<float>(std::atof(SpeedText.c_str()))) };
	RecentLogSink Recent(model::Log::GetSink());
	if (bLive)
	{
		// The console shows one screen that is redrawn; the log goes to the file and to the screen's lower part.
		GbLive = true;
		FileLogSink::SetEchoToConsole(false);
		model::Log::SetSink(&Recent);
		const HANDLE Out{ GetStdHandle(STD_OUTPUT_HANDLE) };
		DWORD Mode{ 0 };
		if (GetConsoleMode(Out, &Mode))
		{
			SetConsoleMode(Out, Mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
		}
		std::fputs("\x1b[2J", stdout);
	}
	// "--sim-gdi[=speed]": a window with the collision boxes and circles, redrawn as the level plays.
	const bool bGdi{ std::strstr(GetCommandLineA(), "--sim-gdi") != nullptr };
	const std::string GdiSpeedText{ ArgumentValue("--sim-gdi") };
	const float GdiSpeed{ GdiSpeedText.empty() ? 1.0f : std::max(0.1f, static_cast<float>(std::atof(GdiSpeedText.c_str()))) };
	const bool bBot{ std::strstr(GetCommandLineA(), "--sim-nobot") == nullptr };
	// --sim-debug: the bot writes its decision trace (bot_*.jsonl) and log (bot_*.log) for the tuner; off it is faster.
	const bool bDebug{ std::strstr(GetCommandLineA(), "--sim-debug") != nullptr };
	const std::string SeedText{ ArgumentValue("--sim-seed") };
	const std::uint64_t SeedBase{ SeedText.empty() ? 1000 : static_cast<std::uint64_t>(std::atoll(SeedText.c_str())) };
	const std::string FileText{ ArgumentValue("--sim-file") };
	// A scenario file outside the campaign: --sim-file=Resources/configs/levels/test/x.json (a path from the game folder).
	const std::string FileId{ "sim_file_level" };
	if (!FileText.empty() && !GameContext::Get<ConfigReader>().LoadConfigFile(FileText, FileId))
	{
		Say("cannot read " + FileText);
		return 1;
	}
	const int Count{ FileText.empty() ? LevelLoader::GetBuiltinCount() : 1 };
	const int First{ Which.empty() || !FileText.empty() ? 0 : std::max(0, std::atoi(Which.c_str()) - 1) };
	const int Last{ Which.empty() || !FileText.empty() ? Count : std::min(Count, First + 1) };

	if (bGdi)
	{
		return ShowLevelCollisions(Views, Which.empty() ? 0 : std::max(0, std::atoi(Which.c_str()) - 1), GdiSpeed, bBot);
	}
	Say("simulation with no window: levels " + std::to_string(First + 1) + ".." + std::to_string(Last) + ", up to " + std::to_string(static_cast<int>(Limit)) + " s each, bot " + (bBot ? "on" : "off"));
	int Failed{ 0 };
	for (int Index = First; Index < Last; ++Index)
	{
		LevelData Level;
		if (!LevelLoader::Load(FileText.empty() ? LevelLoader::BuiltinId(Index) : FileId, Level))
		{
			Say("level " + std::to_string(Index + 1) + ": does not load");
			++Failed;
			continue;
		}
		const auto Begin{ std::chrono::steady_clock::now() };
		float Seconds{ 0.0f };
		bool bFinished{ false };
		bool bWon{ false };
		int Kills{ 0 };
		int Total{ 0 };
		int Shots{ 0 };
		int Damage{ 0 };
		int Hits{ 0 };
		HealthMeter Health;
		{
			// A fixed seed per level (--sim-seed=N changes it): the same tables play the same game, so a change in the tables is the only thing that moves the result.
			model::GameRandom().SetSeed(SeedBase + static_cast<std::uint64_t>(Index + 1));
			LevelRunner Runner;
			const ResourceManifest Manifest;
			if (!ArgumentValue("--sim-difficulty").empty())
			{
				Runner.ScaleByDifficulty();
			}
			if (!Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), Views.GetLayer(), bBot))
			{
				Say("level " + std::to_string(Index + 1) + ": does not start");
				++Failed;
				DestroyAllObjects();
				continue;
			}
			if (bMaps)
			{
				Say(Runner.DescribeMap('\t'));
			}
			if (bDebug)
			{
				Runner.SetBotDebug(true);
			}
			// A line of status every simulated 10 seconds, so a long run shows it is alive.
			while (!Runner.IsFinished() && Seconds < Limit)
			{
				if (bLive)
				{
					// About 30 screens a second; the steps per screen follow the speed (1 is real time).
					const auto FrameStart{ std::chrono::steady_clock::now() };
					const int Steps{ std::max(1, static_cast<int>(std::lround(2.0f * Speed))) };
					for (int Step = 0; Step < Steps && !Runner.IsFinished(); ++Step)
					{
						Runner.Step(1.0f / 60.0f);
						Seconds += 1.0f / 60.0f;
					}
					DrawLiveScreen(Runner, Recent, Index + 1, std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count(), Seconds);
					std::this_thread::sleep_until(FrameStart + std::chrono::milliseconds(33));
					continue;
				}
				for (int Step{ 0 }; Step < 600 && !Runner.IsFinished(); ++Step)
				{
					Runner.Step(1.0f / 60.0f);
					Seconds += 1.0f / 60.0f;
					Health.Sample();
				}
				const double Wall{ std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count() };
				std::printf("\r  level %d: %5.0f s played, %d kills of %d, %.0fx real time   ", Index + 1, Seconds, Runner.GetSession().Kills, Runner.GetSession().TotalEnemies, Wall > 0.0 ? Seconds / Wall : 0.0);
				std::fflush(stdout);
			}
			if (bMaps)
			{
				Say(Runner.DescribeMap('\t'));
			}
			bFinished = Runner.IsFinished();
			bWon = Runner.WasWon();
			Kills = Runner.GetSession().Kills;
			Total = Runner.GetSession().TotalEnemies;
			if (Runner.GetBot())
			{
				Shots = Runner.GetBot()->GetShotsFired();
				Damage = Runner.GetBot()->GetDamageTaken();
				Hits = Runner.GetBot()->GetHitsTaken();
			}
			DestroyAllObjects();
		}
		const double Wall{ std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count() };
		char Line[256];
		std::snprintf(Line, sizeof(Line), "level %d: %s after %.0f s of play (%.2f s real, %.0fx), kills %d of %d", Index + 1, bFinished ? (bWon ? "won" : "lost") : "not finished", Seconds, Wall, Wall > 0.0 ? Seconds / Wall : 0.0, Kills, Total);
		std::printf("\r%-100s\n", "");
		Say(Line);
		std::snprintf(Line, sizeof(Line), "level %d: player health %d of %d, dealt %d damage", Index + 1, Health.PlayerLeft, Health.PlayerMax, Health.Dealt);
		Say(Line);
		// The tuner reads this line too.
		std::snprintf(Line, sizeof(Line), "level %d: player took %d damage in %d hits, bot fired %d shots, %.1f per kill", Index + 1, Damage, Hits, Shots, Kills > 0 ? static_cast<float>(Shots) / Kills : 0.0f);
		Say(Line);
	}
	if (bLive)
	{
		model::Log::SetSink(Recent.GetNext());
		GbLive = false;
		FileLogSink::SetEchoToConsole(true);
	}
	Say(Failed == 0 ? "done" : "done with problems: " + std::to_string(Failed));
	return Failed == 0 ? 0 : 1;
}
} // namespace game::tests
