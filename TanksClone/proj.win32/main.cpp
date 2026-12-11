#include "main.h"
#include <shellapi.h>
#include <string_view>
#include "AppDelegate.h"
#include "cocos2d.h"
#include "core/GameContext.h"
#include "model/base/Log.h"
#include "core/CrashAttachments.h"
#include "platform/CrashReporter.h"
#include "platform/FileLogSink.h"
#include "services/ConfigPacker.h"
#include "tests/CrashTests.h"
#include "tests/SimRunner.h"
#include "tests/TestRunner.h"

USING_NS_CC;

int WINAPI _tWinMain([[maybe_unused]] HINSTANCE hInstance, HINSTANCE hPrevInstance, LPTSTR lpCmdLine, [[maybe_unused]] int nCmdShow)
{
	UNREFERENCED_PARAMETER(hPrevInstance);
	UNREFERENCED_PARAMETER(lpCmdLine);

	// the packing step of a shipping copy: no window, no game
	int ArgumentCount = 0;
	LPWSTR* const Arguments = CommandLineToArgvW(GetCommandLineW(), &ArgumentCount);
	if (Arguments && ArgumentCount == 3 && std::wstring_view(Arguments[1]) == L"--pack-configs")
	{
		return game::PackConfigs(Arguments[2]) ? 0 : 1;
	}
	LocalFree(Arguments);

	const bool bAutomatic = game::tests::IsTestMode() || game::tests::IsCrashProbe() || game::tests::IsBackgroundMode();
	game::CrashReporter::Install(game::tests::GetCrashFolderArgument(), !bAutomatic);

	game::FileLogSink LogSink(game::CrashReporter::GetFolder() + "game.log");
	game::CrashAttachments::Set("game.log", game::CrashReporter::GetFolder() + "game.log");
	game::model::Log::SetSink(&LogSink);

	// Declared first, so the managers outlive the application object.
	game::GameContext Context;
	// Plays levels with a plain loop: no window, no engine start (--sim).
	if (game::tests::IsSimulationMode())
	{
		return game::tests::RunSimulationNoWindow();
	}
	AppDelegate app;
	return Application::getInstance()->run();
}
