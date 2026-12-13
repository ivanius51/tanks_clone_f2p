# TanksClone

A roguelike take on the classic top-down tank shooter, written in C++ on Cocos2d-x.
The player fights through a campaign of levels (maps of any size, with a camera that follows the tank),
destroys waves of enemy tanks, collects coins and buys upgrades between levels.

![Level 1](docs/history/2026-11-20_07_window-position-hd/level_1.webp)

| Boss fight | Editor | Settings |
|---|---|---|
| ![Boss](docs/history/2026-11-20_07_window-position-hd/boss.webp) | ![Editor](docs/history/00_earlier-features/editor.webp) | ![Settings](docs/history/2026-11-20_07_window-position-hd/settings.webp) |

More screenshots and short clips per version: [`docs/history/`](docs/history/).

## Seasons and graphics presets

Each tileset is its own season, with its own forest, water, mud and road.

![Tilesets](docs/history/2026-12-07_112_floor-seasons/seasons.webp)

Graphics presets and the pixel art style: [field](docs/history/2026-12-07_112_floor-seasons/presets_field.webp), [dirt](docs/history/2026-12-07_112_floor-seasons/presets_dirt.webp), [city](docs/history/2026-12-07_112_floor-seasons/presets_city.webp), [snow](docs/history/2026-12-07_112_floor-seasons/presets_snow.webp), [desert](docs/history/2026-12-07_112_floor-seasons/presets_desert.webp).

## Features

- Campaign of levels loaded from JSON; large scrolling maps with a player start point
- Enemy waves from spawners (pools, limits); enemies built from stats, abilities and buffs
- Coins, shop and upgrades, saved profile
- Two weapons (cannon and machine gun), abilities (shield), destructible brick walls
- Merged walls and floors, forest the tanks drive under; graphics presets Low to Ultra and a pixel art style
- Localization (English, Ukrainian, Polish, German, French, Spanish, Russian), MOBA-style HUD, level editor
- Unit tests (engine and headless), menu autotests, replays and a bot that plays levels (`--test`, `--sim`)

## Architecture

MVVM with an engine-agnostic core: the Model is plain C++ (entities, stats, buffs, AI, spawners, fixed-step
deterministic simulation) and the View is a swappable adapter (Cocos now) behind ports for rendering, input, audio,
storage and configs. `model/`, `viewmodel/`, `ports/`, `core/`, `services/` and `game/` name no engine types
(checked by `tools/check_engine_free.py`), and a level runs with no window (`LevelRunner`, `--sim`, `--sim-gdi`) for
bot runs, recordings and headless tests. All game data lives in JSON: a new enemy is a new file. Status and open
items: [`ROADMAP.md`](ROADMAP.md). Rules: [`.agents/rules/`](.agents/rules/) (entry point: [`AGENTS.md`](AGENTS.md)).

## Requirements

- Windows 10/11, Visual Studio 2022 (toolset v143, Windows SDK 10.0.22621.0, "Desktop development with C++")
- **Cocos2d-x 3.17.2** in `cocos2d/` (not 4.x). The engine is not stored in this repository.
- LLVM clang-cl and CMake with Ninja for the default development build (MSVC stays the reference for `dist\`)
- Python 3 (standard library only) for the asset tools; ffmpeg optional, for clips

## Setup

1. Clone the repository.
2. Download Cocos2d-x 3.17.2 (from the
   [cocos2d-x releases](https://github.com/cocos2d/cocos2d-x/releases)) and unpack it so that
   the engine sits in `cocos2d/` in the repository root (`cocos2d/cocos/cocos2d.cpp` must exist).
3. Fetch the engine's prebuilt third-party libraries:
   ```
   cd cocos2d
   python download-deps.py
   ```
   (`download-deps.py` needs Python 2.7, as in the engine itself.)
4. Turn off 3D physics and Box2D in the engine (no Windows libraries are shipped for them): in
   `cocos2d/cocos/2d/cocos2d_headers.props` set `CC_USE_3D_PHYSICS=0` (and keep Box2D/Bullet off).
5. Copy the engine changes over the engine: `engine_patches/cocos2d/` onto `cocos2d/` (overwrite). They add a WAV decoder
   (3.17 on Windows plays only OGG and MP3, so every game sound would be silent) and output device selection.
6. Build the engine once into `libs/<Debug|Release>/` with `tools\engine_libs.ps1` (the game builds only link these binaries; `tools\build.ps1` runs it when needed).
7. Open `proj.win32/TanksClone.sln` in Visual Studio, or build from the command line (below).

## Build and run

```
tools\build.ps1 -Configuration CMakeTest
build\cmake-clang-test\bin\TanksClone\TanksClone.exe --test --background
```

MSVC (reference build, fills `dist\`): `tools\build.ps1` or
`MSBuild proj.win32\TanksClone.sln /p:Configuration=Debug /p:Platform=Win32 /p:PlatformToolset=v143 /m`,
then `dist\Test\TanksClone.exe --test --background`. More modes and the full workflow: `.agents/rules/workflow.md`.

| | Debug | Test | Release |
|---|---|---|---|
| optimizations, engine | no, Debug | yes, Release | yes, Release |
| `--test[=mode]` autotests | yes | yes | no |
| engine stats (FPS, draw calls) | F3 | F3 | no |
| `.pdb` symbols in dist | yes | yes | no |

`Test` is Release optimizations plus debug tools (`TANKS_DEBUG_TOOLS`) for a fast `--test` run and performance checks.
After each build `tools/make_dist.ps1` copies the exe, engine DLLs and `Resources/` into `dist/<Configuration>/`.
Release archives: `tools/make_release.ps1 -Build` produces `dist/TanksClone-<version>-win32.zip` and `-test-win32.zip` from the Clang builds (they need SDL2 in `third_party/`).

Autotests (`--test[=mode]`, Test or Debug build; exit code 0 = all passed, report in `test_report.txt`). Modes: `short` (default), `unit`, `menu`, `editor`, `benchmark`, `simbench`, `campaign`, `audio`, `crash`, `full`; details in `.agents/rules/workflow.md`.
`--background` keeps the window behind other windows; don't combine it with `--showcase`.

`--test` writes its profile and custom level to `%TEMP%\TanksCloneTests`; the real profile is untouched.
`--showcase <folder>` (Debug, Test) saves screenshots of all screens and levels plus frames of a 5-second bot clip;
`python tools/make_gif.py <folder>/clip clip.gif` turns them into a GIF.

## Controls

WASD / arrows: move. Space: fire. Q / Tab: cannon / machine gun. E: ability (shield). Esc: pause. F3: engine stats (Debug, Test).

## Project layout

```
Classes/        game code (core, game, services, scenes, ui, tests)
Resources/      everything the game reads at runtime (goes into the build)
  configs/      JSON: objects, enemies/, levels/, strings/, resources.json
  textures/     atlases .plist + .png, generated from ../reference_assets/art/ (do not edit by hand); textures_hd/ for HD
  sounds/       .wav
  fonts/        fonts (OFL: Press Start 2P, PT Sans) and their licenses
../reference_assets/art/, art_hd/   source frames for the atlases (not shipped)
tools/          Python/PowerShell scripts: art, atlases, icons, sounds, dist, release, clips
docs/history/   screenshots and clips per version
proj.win32/     Visual Studio project (maintained)
proj.android, proj.ios_mac, proj.linux   Cocos template projects, not maintained
cocos2d/        engine (not in git, see Setup)
dist/           built copies of the game (not in git)
```

## Assets

- New frame: PNG in `reference_assets/art/<atlas>/`, then `python reference_assets/tools/pack_atlases.py` (check with `--check`).
  Frame names are unique across all atlases; tileset frames are prefixed (`desert/wall_brick`).
- New enemy: `configs/enemies/<Id>.json` with `"atlas": "textures/enemies/<Id>.plist"` and frames in `reference_assets/art/enemies/<Id>/`.
- New tileset: frames in `reference_assets/art/tilesets/<name>/`, entry in `configs/resources.json`.
- Current art and sounds are generated placeholders (`reference_assets/tools/gen_placeholder_art.py`, `gen_placeholder_sounds.py`, `gen_app_icons.py`).
