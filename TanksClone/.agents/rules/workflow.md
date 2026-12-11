# Workflow

**Trigger:** Read before building, running tests, or finishing a task.  
**Project:** `TanksClone`

## Verify Command (Sync + Format + Build + Test)
Run this single script after changes (never edit `.vcxproj` / `.vcxproj.filters` manually or build the prebuilt engine in `libs\`):
- **Iteration:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools\verify.ps1` (runs `sync_vcxproj.py`, `clang-format` on changed files, incremental `CMakeTest` LLVM build, and `--test=unit --background`).
- **Other test modes:** Add `-TestMode <mode>` where `<mode>` is `short` (unit + small fields), `unit`, `menu`, `editor`, `benchmark` (requires focused window), `simbench`, `campaign`, `audio`, `crash`, or `none`. Ask the user before running `full`.
- **Long tests:** Add `-MaxTime <s>` (default 30s timeout).
- **Big task sign-off:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools\verify.ps1 -FullCheck -TestMode short` (builds MSVC `Debug`/`Test`/`Release` + `clang_check.py`).
- **Clean rebuild:** Only after changing `CMakePresets.json` / `CMakeLists.txt`.

## Commits
- No `Co-Authored-By: Claude ...` trailer and no "Generated with Claude Code" line in commit messages or PR descriptions (also off in `.claude/settings.json`).

## Review Before Commit (very important)
Before every commit that will be pushed, after your own tests pass:
1. Start a new independent local session (`start_session`, `context: "fresh"`, model Haiku or Sonnet, never your own session) as a fast **reviewer** of the change. Brief it with the diff range (`git diff` / commit range), the intent in 2-3 sentences, and `code-style.md` + `architecture.md`; ask for a read-only review (correctness, layer boundaries, missing tests), with no edits.
2. Read its report, fix the real findings (re-run `verify.ps1`), and say in your final report what it found and what you changed.
3. Then `git fetch` and merge `origin/master` into the working branch **before** the push. If it brought changes, re-run `verify.ps1` (and check the merged result builds and passes), and have the reviewer look at the merge if it touched your files. Fast-forward `master` only after that.
4. Only then commit and push. Do not skip it for "small" changes; if the reviewer cannot be started, tell the user instead of pushing silently.

## Before Done
1. **Self-review:** Check naming/comments (`code-style.md`), no new singletons, MVVM layer boundaries respected, and `/** */` doc comment on every new main class.
2. **Verify:** Run `tools\verify.ps1` above and confirm `[4/4] Tests ... PASSED`.
3. **BIG features only:** Create `docs/history/<YYYY-MM-DD>_<NN>_<name>/` with 1–3 PNGs, `clip.mp4` (if animated), and brief English `notes.txt`, plus a line in `docs/history/CHANGELOG.md` (`dist\Test\TanksClone.exe --showcase <folder>` + `tools\make_clip.ps1`).
4. **Report:** State honestly what was checked (including the reviewer session's findings), what was not, and any failing tests.
- Move/regroup sources: `python tools/move_sources.py moves.txt` (git mv + include rewrite), then verify.ps1 -Reconfigure.
