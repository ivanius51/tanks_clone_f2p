# Project memory

Read at session start. Keep short: one fact per line, update/delete stale items. Rules: `.agents/rules/` | Plan: `ROADMAP.md` | History: `docs/DESIGN_NOTES.md`.

## Git & Workflow
- Working copy: `F:\tanks_clone_f2p-master\TanksClone` (git root: `F:\tanks_clone_f2p-master`).
- Small local commits per step; after the reviewer session, merge `origin/master`, push, and fast-forward `master` for every finished item (`workflow.md`).
- Formatter: clang-format only (VS Code is set to it in `.vscode/settings.json`).
- Parallel threads: stage only own files by path; never run `git stash`, `reset`, or `checkout`.
- Before every commit+push: a fresh Haiku/Sonnet reviewer session reviews the change (see `workflow.md`, "Review Before Commit").
- Audit/review tasks: report findings and ask before reworking.
- Never bypass permission blocks without explicit confirmation.
- Docs and rule files are in English.

## Build & Testing
- Dev loop: `tools\build.ps1 -Configuration CMakeTest` (LLVM `clang-cl` + Ninja, links `libs\`, uses `/clang:-U__SSE__`), then `build\cmake-clang-test\bin\TanksClone\TanksClone.exe --test=unit --background`.
- Run `--test` via bash (`> file 2>&1`); PowerShell pipes capture no output.
- Test modes (pick per task): `--test` (short), `--test=unit`, `--test=menu`, `--test=editor`, `--test=benchmark`, `--test=simbench` (~1300 allocs/s baseline), `--test=campaign`, `--test=audio`, `--test=crash`, `--test=full` (ask user first).
- Showcase: `--showcase <dir> --part=editor --background` or `--part=matrix` (~114s). Offscreen at any size, no window: matrix is built in (720p..2160p, 4:3/16:9/21:9); `--part=weather|floors|walls|bricks --size=2560x1440` (or 7680x4320) renders one shot per tileset through `SetVirtualFrame` + `CocosFrameCapture` (tests/Showcase.cpp). New parts: pass `GShow.SizeWidth/SizeHeight` in the Shot and call `SetVirtualFrame` in its Show.

## Core Invariants
- Progression is per `PlayerProfile` (`GetOwner()`, `GetForSeat(n)`), machine settings are `DeviceSettings` (`GetSettings()`); each profile has its own coins (guests keep what they earn).
- Engine physics (`box2d`/`bullet`) disabled.
- Model is pure C++ (`TArray`, `TMap`, `THandle`, `TUniquePtr`, `FPersistentString` ids).
- Configs: read via `model::IConfigNode` and registry ids (`cfg.*`, `core/ResourceIds.h`); never use `"configs/"` string literals.
