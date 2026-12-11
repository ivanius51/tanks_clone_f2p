#pragma once

namespace game::tests
{
/**
 * "TanksClone.exe --sim[=<levels>] [--sim-seconds=<n>] [--sim-nobot] [--sim-map] [--sim-live[=<speed>]] [--sim-gdi[=<speed>]] (with --sim-nobot: you drive with arrows or WASD and space)": plays built-in levels with a plain loop and the bot, with no window
 * and no atlases (views draw nothing). A console window shows each level as it runs and the result; the same lines go to game.log.
 * Returns the exit code (0: every level ran). The game context must exist; the engine's director is not started.
 */
int RunSimulationNoWindow();

/** True when started with --sim. */
bool IsSimulationMode();
} // namespace game::tests
