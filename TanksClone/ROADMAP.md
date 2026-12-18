# TanksClone Roadmap

Open work only. Finished parts and their details are in `docs/ROADMAP_ARCHIVE.md` (not read at session start).

Statuses: 🔧 in progress · ⬜ planned

Order: infrastructure → engine-independent core (MVVM) → base defense → scrolling → editor.

## ⬜ Network multiplayer (Steamworks)

Depends on the engine-independent core (MVVM) and deterministic fixed-step simulation.

- ⬜ **Network port** (Model interface, independent of Steam and the engine): connect, send player commands, receive state, player-joined/left events. Implementations: local (tests, same-PC play), LAN (UDP), Steam.
- ⬜ **Synchronization:** deterministic lockstep first (same commands + same seed, only commands on the wire, state hash compared every N steps). Alternative for PvP: server-authoritative with interpolated snapshots.
- ⬜ **Steamworks SDK:** lobbies (`ISteamMatchmaking`), invites through the overlay, Steam Networking Sockets with relay. SDK only in the Steam build configuration.
- ⬜ **LAN:** discover games by broadcast, without Steam.
- ⬜ **Modes:** co-op first (2 players against waves, shared base), then PvP (teams, base capture).
- ⬜ **Optional:** achievements, Steam Cloud saves, leaderboards.
- ⬜ **Tests:** two simulations over a local network port with bots; states match (hash) after N minutes; simulate latency and packet loss.

## ⬜ Balance and difficulty

- ⬜ **Upgrade prices:** now linear (`base_cost + cost_step × level`). Compute income per level (enemy coins + victory bonus) and tune so a campaign run buys about 60–70% of upgrades; consider geometric growth.
- ⬜ **Enemy difficulty curve:** table level → enemy count, `max_alive`, interval, Light/Medium/Heavy/Boss mix; gradual scaling, breather levels, a boss every Nth level; a bot measures time and HP lost per level.
- ⬜ **Ammunition economy:** 20 starting shells and `A` bonuses must not leave players stuck (machine gun is the fallback); tune bonus and drop chance and amount.
- ⬜ **Difficulty modes** (easy / normal / hard): JSON multipliers (enemy health and damage, bullet speed, enemy count, coins) in `configs/difficulty.json`; settings selection and a record per mode.
- ⬜ **Weapon and wall balance:** cannon vs machine-gun DPS, shots to break brick and wood, is the cannon redundant.
- ⬜ **Automated balance checks:** bot plays each mode N times with different seeds; report win rate, time, remaining HP, ammo.

## ⬜ Quality and standards

- ⬜ **Rename constants** from `UPPER_SNAKE_CASE` to `PascalCase` (`PLAYER_NAME` → `PlayerName`, `TILE_SIZE` → `TileSize`).
- ⬜ `/** */` doc comment for every main class.
- ⬜ **Data-driven:** everything tunable in JSON (input, `configs/ui`, balance, resource ids, tables, defaults, strings): audit and work order in `docs/DATA_DRIVEN_PLAN.md`.
- Rules: `.agents/rules/` (layout enforced by `.editorconfig` and `.clang-format`); self-review checklist in `workflow.md`.

## 🔧 Engine-independent core (MVVM)

Goal: logic that works with any renderer (Cocos, web, Android, other). Do this before scrolling: separating logical entities from nodes is also needed for virtualization.

1. ✅ **Model:** pure C++ without `cocos2d` (`model/`, `viewmodel/`, `ports/`, `core/`, `services/`, `game/` are checked by `tools/check_engine_free.py`); own vector/rectangle types, seeded `model::Random`, fixed-step `LevelSimulation`.
2. ✅ **Ports** (`ports/`): audio, storage, input, display, file source, frame sink, log sink, view factory and object visual (render side), merged walls. Cocos adapters are in `platform/cocos` and `view/cocos`. The clock is `model::SimulationClock` driven by `CocosClockDriver`; there is no separate `IClock` port and none is wanted (the model owns time, the engine only ticks it).
3. 🔧 **ViewModel:** `viewmodel/` holds the object state, HUD, menu and widget definitions; ⬜ more HUD values and events are still computed in the View.
4. ✅ `cocos2d::Value`/`ValueMap` is gone from `game/` and `model/` (only `platform/cocos/LegacyProfile.cpp` keeps it, on purpose); the scheduler is the model `Scheduler`.
5. 🔧 Dependency injection: `GameContext` owns all managers; `model/` never calls `GameContext::Get()` (done). ⬜ `game/` (28 files) and `viewmodel/` (`GameObjectState`) still do; pass managers in when a class is touched.
6. ✅ Tests and bots run against the Model without a window: `LevelRunner` (null views, seeded, recording and replay), `--sim`, the `--sim-gdi` collision viewer, and `tests/unit/headless` (283 of 431 unit tests).
7. ⬜ **Library split:** the sources are still one executable (`CMakeLists.txt`); a window-less `TanksTests` target (core + model + game + headless tests, no Cocos) is not started. The headless tests already compile with `cocos2d` poisoned, so the split is mostly CMake work.
8. ⬜ **Console View as proof:** not started. A text view could sit behind `IViewFactory` like `NullViewFactory`; the PGE collision window (`tests/CollisionView.cpp`) is a first non-Cocos view of the model.
- ✅ Loaders → plain structs: AI settings, enemies and stats, levels (`LevelDataLoader`), object factory configure.

### Simulation into the model (plan, 2026-11-24)

The Model owns all state and rules; the engine supplies services through ports (clock, collision, render, audio, storage, background I/O); the View only draws. Done: clock and event log.

- ✅ Pure deciders: `model::ResolveProjectileHit` (shell vs target), `model::ResolveTankHit` / `ResolveArmor` / `SideHitTracker` (`model/combat/HitResolver.*`, used by `Vehicle`), unit-tested. ⬜ Blast and pickup rules still inline (`Bullet::Land`, `Pickup::Collect`).
- ✅ Collision: `model::PhysicsWorld` (`model/physics/`) on model rectangles; nodes follow positions.
- 🔧 Entity state into the model: done for pickups (`PickupLifetime`), the spawner (`WaveSchedule`) and bullets (`ShellFlight`). A tank is a set of components (`model::IComponent`, `ComponentSet`, `TankComponents`): ammo, cover, weapon rack, difficulty scales, rewards, driver flags, phases, stats, buffs, ability loadout, armor; stats, buffs and `AbilityDef` are `game::model` types. Health and damage stay in the shared `model::GameObject`; wreck size is `ResolveWreckHealth`. ⬜ Left in `Vehicle`: the running `Ability` objects, AI and bot, weapon lists, `ChargeState` / `TurnState`, ground state; then the Cocos object becomes a view of a model entity id.
- 🔧 `LevelSimulation` runs the level without the engine (`BeginFrame`, `UpdateObjects`, `UpdateRules`); ⬜ one `Step(dt)` with a fixed order, driven by the clock driver.
- ⬜ Render port: the model emits "effect X at P", "sound Y", "camera shake"; a view adapter turns them into Cocos calls.
- Background threads only for I/O (config and texture loading, saves); the model stays single-threaded and deterministic.

### Game objects off the engine node (plan, updated 2026-12-03)

Goal: the level runs on model and viewmodel types alone; Cocos is one view among others, so a level can be simulated with no scene (fast bot-vs-enemies runs for AI tuning) and views can be dropped or rebuilt freely.

Done (master a97e3efa):
- ✅ Objects hold no node: `ObjectsFactory` builds the object, then the node, and hands a `CocosObjectVisual` to `GameObjectState::AdoptVisual`; positions come from the model (`view::cocos::ToCocos(Object->GetPosition())`); tests and view code find a node with `ObjectsFactory::FindNode`; bullets are made with `CreateBeside`.
- ✅ `game::GameObject` is gone: `GameObjectState` is used everywhere; destroy/kill callbacks and destroy-on-detach live in the state.
- ✅ Size from config: the model computes the `size_tiles` fit (`FitVisualToConfiguredSize`), the visual applies it through `IObjectVisual::SetScaleXY`.
- ✅ Culling: objects outside the camera view are hidden through `IObjectVisual::SetCulled`.
- ✅ Bullet reuse: destroyed bullets are `Reinit()`-ed at pool time (so their physics bodies leave the world) and pooled with their Cocos nodes (`ResetNode`/`ReuseNode`), up to 128 each.
- ✅ Headless visuals (shortcut): `view::cocos::SetHeadlessVisuals(true)` makes object visuals colored size-only rectangles (player green, enemy red, bullet yellow, wall brown, pickup cyan); no sprites, shadows, animations, effects, wall drawing, tank look, floor or wall merging. The scene and window stay. Switches (debug builds): `--headless-visuals`, `--test-speed=<n>` (up to 4 in real frames, above that fixed 1/60 s steps per drawn frame), `--test-only=<text>` (level cases by name, no unit tests first), `verify.ps1 -Visible -ExtraArgs "..."`; the pause menu has a debug Speed button. `--test=simbench` runs at 94-117x real time (17x before). Headless runs are not outcome-identical to normal runs (bot cases such as the bullet clash flip with any timing change; not a render effect).

Next, in order:
1. ✅ Node-level view code is out of `game/`: effects, layers, shadows and tank look are in `view/cocos/fx/` (`game::view::cocos`); `ObjectsFactory` keeps the model objects and talks to `ports::IViewFactory` (`CocosViewFactory`, which also does headless). Game objects still call into the view directly (`Vehicle` owns `TankLook`, the spawner calls `effects::SpawnFlash`); those go with steps 2-4.
2. ✅ Game logic asks `IsInWorld()`, not for a visual; a simulation without views can place objects itself. It still has to give them their sizes (today they come from the view).
3. ✅ `game/` names no Cocos types: model vectors and rectangles, tank look and wall drawing behind `IObjectVisual`, merged walls behind `ports::IMergedWalls`, the tank wreck is made by `Vehicle`. Some services it uses still include the engine.
4. ⬜ Fold the destroy and kill callbacks into model events (`model::GameEvents`). ~0.5 day.
5. ✅ Model level loop: `LevelSimulation` (physics frame, objects, spawner, script, win/lose) driven by the scene or by `LevelRunner` with no window. ⬜ The runner lacks the scene's difficulty scaling, death penalty and result handling; campaign and custom levels are not in `--sim` yet.
6. ⬜ Small leftovers: a unit test for bullet reuse and other poolable types; decide whether headless becomes the default for batch runs (an option, never for the shipped game).

### Own base library (`Classes/templates/`)

Mostly done (callbacks, stored strings, containers, pools, smart pointers, allocation counter; see archive). Open:
- ⬜ `TDelegate`/`TMulticastDelegate` have no user yet.
- ⬜ ~1800 `std::string` remain (Cocos boundary, UI texts, tests); migrate per area when touched.
- ⬜ Arenas Frame/Level/Session owned by the simulation.
- 🔧 Move `TRefCounted`/`THandle` definitions from `model/RefCounted.h` into `templates/` (a forwarding header exists); move `TConfigCatalog`/`TWeightedTable` when touched.

### After release: binary configs

- ✅ Release packs every config but the localization into `configs.pak` (binary values, shared string table, zlib; `model::config_pack`). Open: per-type `Encode`/`Decode` straight into objects, loading on the `WorkQueue`.
- JSON stays the source format (edited by hand, read by Debug/editor builds); shipping builds read binarized configs packed into archives, straight into memory objects (enum names and ids become ints via the string store).
- Localization stays text. Today `StringsManager` loads `configs/strings/<language>.json` through `ConfigReader` as a `cocos2d::ValueMap` and looks up by `std::string`; it moves to `IConfigNode` and string-store ids in the loaders work.
- Every config type gets symmetric `Encode`/`Decode` in the adapter layer next to the JSON reader; a tool converts JSON → binary at build time; tests check JSON → binary → object round trips.
- File access through a small stream IO port (`std::istream`/`std::ostream`), so loaders work for files, archives and in-memory test data.

## ⬜ Open from infrastructure

- ⬜ Resolution: sprites 32x32 scale x2 (pixel art); sets for 1x/2x/4x, check `SHOW_ALL` on other aspect ratios, big fonts and HUD at 4K.
- ⬜ Real art instead of generated placeholders (base sprites whole/ruins; enemy previews for the editor); sounds are placeholders too.
- ⬜ Find unused files and frames; placeholder for missing configs.
- ⬜ Resource manager: binary configs through `WorkQueue`; streaming map chunks.
- ✅ `model/`, `viewmodel/`, `ports/`, `core/` and `game/` name no engine types (`tools/check_engine_free.py`, run by verify.ps1); shipped files are read through `ports::IFileSource`.
- ⬜ Still on the engine: `GameScene`/editor/test-runner keyboard listeners. `services/` is engine-free (the engine side of resources lives in `platform/cocos` and `view/cocos/FrameLookup`).

## ⬜ Base defense

Optional, enabled per level (levels without a base work as now).

- `B` map tile and `Base : PhysicsObject` (data in `configs/base.json`: health, sprite, ruined sprite); level field `"base": { "health": 10 }` (without it, ignore `B` or report a validation error).
- Defeat when the base is destroyed; victory needs all waves destroyed and the base alive.
- Enemies: `BaseHunter` AI leading tanks to the base (grid pathfinding around walls, shooting through bricks); some enemies choose between base and player.
- HUD: base health bar in the top bar, warning when attacked.
- Bonuses: base repair, fortification (temporary walls), base shield ability.
- Editor: base tile and health field; validate exactly one base and enemy reachability.

## ⬜ Scrolling and large levels

Levels extend beyond the screen: JSON defines the map size (any size), player start, zones and spawners; all objects exist virtually, only the visible area is rendered. Level format: `size` (columns × rows), `player_start`, chunks or contiguous rows; compatible with single-screen levels. Minimap as a separate UI element (outline, player, base, spawners, enemies in range; openable as a full map).

- **Data:** rows of any height (e.g. 40–200), width 16; logical entities (`GameObject`) exist without nodes, a node only for entities in the view window; static tiles stored as a grid, not objects.
- **View window:** camera follows the player with damping within level bounds; visible rows plus a 2-row margin above and below, next row prepared ahead; nodes of leaving rows return to a pool and are reused; a damaged wall stays damaged when its row returns (state lives in data).
- **Simulation:** far enemies use a simplified grid mode without nodes; near ones (≤ N rows) run fully; collision and `findObjectIf` use a spatial grid (row buckets); bullets exist only in the active area; spawners work over the whole world, waves can be tied to zones (player reaches row N).
- **Integration:** HUD and minimap; editor scrolling, height changes and wave zones; checkpoints inside a large level; performance test with 200 rows and hundreds of enemies, node counter in debug mode.

## ⬜ Level editor (resume after the HUD, base and scrolling)

Today: 8-tile palette, mouse drawing, enemy counter, saving, testing; writes only the simple level format (one wave, default spawner). Plan:

1. **Spawners** `E`, `1`–`9` in the palette; a click opens a panel with the pool (enemy classes and/or specific enemies from `EnemyCatalog`), exclusions, a colored numbered marker on the map.
2. **Waves** panel (add / remove / reorder): `delay`, `max_alive`, `interval`, rows "spawner × count"; total enemy count; writes the extended format (`spawners`, `waves`).
3. **Enemy builder:** writes `configs/enemies/<Id>.json` (class, stats sliders, abilities with parameters, buffs, AI, color, reward, tank preview) to a writable folder; `EnemyCatalog` picks it up without rebuilding.
4. **Buff and ability builders:** edit `buffs.json`, stat modifiers, icon.
5. **Level settings:** name, background/decor, base, level size.
6. **Conveniences:** undo/redo, fill and rectangle tools, mirror, several custom levels, import/export, reachability validation.
7. **Test launch** from any point; return to the editor with the same state.

## 🔧 Fake 3D rework: open items (steps 1-20 done, see archive)

One camera, one light and heights drive every fake-3D effect (`model/ViewCamera`, `SceneLight`, `DepthHeights`, `configs/looks/depth_look.json`, manager `services/DepthLook`).

- ⬜ `SetLevelLight` is not called by the level loader (per-level light: night, noon, sunset).
- ⬜ Shadow layer softness is not applied yet; flash facing term (normal maps) not done.
- ⬜ Step 17: the benchmark is step-bound (2.94 ms/frame in every 3D setting) and hardly sees drawing cost; `--test=simbench` passes but its note comes out empty (`RunSimBench` does not run before the case is recorded). Make the benchmark draw-bound, fix the note, re-measure.
- ⬜ Step 21: remove the old keys (`tilt.squash/wall/turret_raise/turret_shadow*`, `global_shadow`, `tank_shadow`, `side_face_px`, `edge_light`) and their fields once every consumer is switched; history entry with screenshots and a clip.
- ⬜ Per-cell wall heights: (22) a height layer in level data, default from the material's height in depth_look.json, painted in the editor; shadow length and side face come from the cell height; (23) CPU and cached bakers walk the shadow ray and stop where the ground is above it, the GPU path gets heights as a small texture (one texel per cell); (24) gameplay may read the layer later (bullets over low walls, tanks hiding behind tall ones), the Model gets the height as data.

## ⬜ ImGui as the editor UI (saved for later, 2026-12-14)

For `WidgetEditorScene`, the gameplay effects editor and a possible level editor. Game UI stays on our own widgets.

- Editor state stays engine-free (`viewmodel::*EditSession`); panels depend only on it and Dear ImGui (MIT), so they move between platforms and engines.
- Only the backend (window, input, rendering) is per engine; the cocos one goes in `Classes/platform/cocos/`.
- Built only with `TANKS_ENABLE_DEBUG_TOOLS`.
- Spike (2026-12-17, branch `imgui-editor`, not merged): `ui/imgui/ImGuiHost` (render-queue node + OpenGL3 backend, polled GLFW mouse) and `ui/imgui/WidgetEditPanel` (the numbers panel over `WidgetEditSession`), opened by the "ImGui" button. Draws in screenshots; mouse clicks, text input and keyboard navigation are not tried yet. Do not call `GL::invalidateStateCache()` inside the render queue (it resets the matrix stack).

## ⬜ Next in queue

- Balance upgrade prices and level difficulty
- Map buff bonuses (shield and fire-rate tiles)
- Music and more sounds; volume settings
- Controls: gamepad and key rebinding
- Multiple players (local co-op). Local profiles with their own upgrades, damage, colours, wallets and per-seat results are done; a profile window (name, preset turret and hull colours) is done too; next: online play (RGB sliders later).
- Mobile platforms (on-screen buttons and HUD scaling)
- Tests: automatically validate configs (JSON validator at startup)
