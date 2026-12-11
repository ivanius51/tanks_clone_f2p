#include "tests/SimRunner.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "cocos2d.h"

#include <windows.h>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/ObjectsFactory.h"
#include "game/objects/GameObject.h"
#include "game/objects/Vehicle.h"
#include "game/ResourceManifest.h"
#include "game/components/Buff.h"
#include "game/headless/NullView.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/LevelLoader.h"
#include "game/level/LevelRunner.h"
#include "model/base/Log.h"
#include "services/ConfigRefs.h"
#include "services/AudioManager.h"
#include "services/DifficultyManager.h"
#include "services/InputManager.h"
#include "services/LevelLegendManager.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "services/UpgradeManager.h"
#include "tests/TestRunner.h"

namespace game::tests
{
namespace
{
	std::string ArgumentValue(const std::string_view InName)
	{
		const std::string Line = GetCommandLineA();
		const size_t At = Line.find(InName);
		if (At == std::string::npos)
		{
			return {};
		}
		const size_t ValueAt = At + InName.size();
		if (ValueAt >= Line.size() || Line[ValueAt] != '=')
		{
			return {};
		}
		const size_t End = Line.find(' ', ValueAt);
		return Line.substr(ValueAt + 1, End == std::string::npos ? std::string::npos : End - ValueAt - 1);
	}

	void Say(const std::string& InLine)
	{
		std::printf("%s\n", InLine.c_str());
		std::fflush(stdout);
		model::Log::Info("sim: %s", InLine.c_str());
	}

	void OpenConsole()
	{
		if (AllocConsole() || GetConsoleWindow())
		{
			FILE* Unused = nullptr;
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
		GameContext::Get<ProfileManager>().Get() = PlayerProfile();
		// No window and no speakers: nothing may start a sound.
		GameContext::Get<ProfileManager>().Get().bSoundEnabled = false;
		GameContext::Get<AudioManager>().SetEnabled(false);
	}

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
	std::string Folder = Path;
	Folder = Folder.substr(0, Folder.find_last_of("\\/") + 1);
	cocos2d::FileUtils::getInstance()->setDefaultResourceRootPath(Folder + "Resources\\");

	GameContext::Get().Initialize();
	LoadDataWithoutEngine();

	headless::NullViewFactory Views(TileSize);
	GameContext::Get<ObjectsFactory>().SetViewFactory(Views);

	const std::string Which = ArgumentValue("--sim");
	const std::string SecondsText = ArgumentValue("--sim-seconds");
	const float Limit = SecondsText.empty() ? 120.0f : static_cast<float>(std::atof(SecondsText.c_str()));
	const bool bMaps = std::strstr(GetCommandLineA(), "--sim-map") != nullptr;
	const bool bBot = std::strstr(GetCommandLineA(), "--sim-nobot") == nullptr;
	const int Count = LevelLoader::GetBuiltinCount();
	const int First = Which.empty() ? 0 : std::max(0, std::atoi(Which.c_str()) - 1);
	const int Last = Which.empty() ? Count : std::min(Count, First + 1);

	Say("simulation with no window: levels " + std::to_string(First + 1) + ".." + std::to_string(Last) + ", up to " + std::to_string(static_cast<int>(Limit)) + " s each, bot " + (bBot ? "on" : "off"));
	int Failed = 0;
	for (int Index = First; Index < Last; ++Index)
	{
		LevelData Level;
		if (!LevelLoader::Load(LevelLoader::BuiltinId(Index), Level))
		{
			Say("level " + std::to_string(Index + 1) + ": does not load");
			++Failed;
			continue;
		}
		const auto Begin = std::chrono::steady_clock::now();
		float Seconds = 0.0f;
		bool bFinished = false;
		bool bWon = false;
		int Kills = 0;
		int Total = 0;
		{
			LevelRunner Runner;
			const ResourceManifest Manifest;
			if (!Runner.Start(Level, Manifest.GetTilesetName(Level.Tileset), Views.GetLayer(), bBot))
			{
				Say("level " + std::to_string(Index + 1) + ": does not start");
				++Failed;
				DestroyAllObjects();
				continue;
			}
			if (bMaps)
			{
				Say(Runner.DescribeMap());
			}
			// A line of status every simulated 10 seconds, so a long run shows it is alive.
			while (!Runner.IsFinished() && Seconds < Limit)
			{
				Seconds += Runner.RunUntilFinished(1.0f / 60.0f, 10.0f);
				const double Wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
				std::printf("\r  level %d: %5.0f s played, %d kills of %d, %.0fx real time   ", Index + 1, Seconds, Runner.GetSession().Kills, Runner.GetSession().TotalEnemies, Wall > 0.0 ? Seconds / Wall : 0.0);
				std::fflush(stdout);
			}
			if (bMaps)
			{
				Say(Runner.DescribeMap());
			}
			bFinished = Runner.IsFinished();
			bWon = Runner.WasWon();
			Kills = Runner.GetSession().Kills;
			Total = Runner.GetSession().TotalEnemies;
			DestroyAllObjects();
		}
		const double Wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
		char Line[256];
		std::snprintf(Line, sizeof(Line), "level %d: %s after %.0f s of play (%.2f s real, %.0fx), kills %d of %d", Index + 1, bFinished ? (bWon ? "won" : "lost") : "not finished", Seconds, Wall, Wall > 0.0 ? Seconds / Wall : 0.0, Kills, Total);
		std::printf("\r%-100s\n", "");
		Say(Line);
	}
	Say(Failed == 0 ? "done" : "done with problems: " + std::to_string(Failed));
	return Failed == 0 ? 0 : 1;
}
} // namespace game::tests
