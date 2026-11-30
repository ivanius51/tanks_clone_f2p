# Workflow

**Trigger:** Read before building, running tests, or finishing a task.  
**Project:** `TanksClone`

## Build
- **Iteration:** Run ONE incremental LLVM build (`tools\build.ps1 -Configuration CMakeTest`, which copies to `dist\Clang_Test\`), then run `build\cmake-clang-test\bin\TanksClone\TanksClone.exe --test=unit --background`.
- **Clean rebuild:** Only when changing compile flags (`CMakePresets.json` / `CMakeLists.txt`). Stop `TanksClone.exe` before building.
- **Big task sign-off:** Run MSVC `tools\build.ps1` for `Debug`, `Test`, and `Release` (build-only for Release), plus `python tools/clang_check.py` (must report 0 problems).
- **Engine & Debug:** Never build Cocos2d-x directly; it is prebuilt in `libs\` via `tools\engine_libs.ps1` (only rebuild if `engine_patches\` or engine version changes). Use `Debug` only for crashes `Test` cannot reproduce.

## Tests
- **Execution:** Run on Test builds only (`build\cmake-clang-test\bin\TanksClone\TanksClone.exe --test[=mode] --background`, or `dist\Test\TanksClone.exe` for MSVC). Drop `--background` only when capturing screenshots. Redirect output via bash (`> file 2>&1`); PowerShell pipes capture nothing.
- **Modes (pick only what fits):** `--test` (short: unit + small fields), `unit`, `menu`, `editor`, `benchmark` (FPS/crowd; fails if window unfocused due to 20 FPS cap), `simbench` (1000 fixed steps: ms & allocs/step), `campaign`, `audio`, `crash` (child processes must exit 2 with report + minidump). Add a split mode if none fits.
- **Limits & Rules:** Ask the user before running `--test=full`. Runs time out at 30s (`exit 124`, `TIMEOUT` in `test_report.txt`; override with `--max-time=<s>`). Run long tests in the background and wait for all build/test processes to finish. Put as much logic as possible into fast unit tests.

## Before Done
1. **Self-review:** Check naming/comments (`code-style.md`), no new singletons, MVVM layer boundaries respected, `/** */` doc comment on every new main class, and new files added to `.vcxproj` / `.vcxproj.filters`.
2. **Verify:** Run the build and matching test mode above.
3. **BIG features:** Create `docs/history/<YYYY-MM-DD>_<NN>_<name>/` with 1–3 PNGs, `clip.mp4` (if animated), and a brief English `notes.txt`, plus an entry in `docs/history/CHANGELOG.md`. Capture via `dist\Test\TanksClone.exe --showcase <folder>` (30 fps into `<folder>/clip/`) and `tools\make_clip.ps1 -Frames <folder>\clip -Output <folder>\clip.mp4`.
4. **Report:** State honestly what was checked, what was not checked, and any failing tests.
