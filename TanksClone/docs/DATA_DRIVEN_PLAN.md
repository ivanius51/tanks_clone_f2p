# Data-driven TanksClone: one plan

Status (2026-12-11): sections 3 and 4 are implemented and summarised below (their long specs are in git history before this commit); sections 5-6 are the open audit and work order. Plan written 2026-11-21. One document for making everything a designer, player, platform, mod or update could
want to change live in JSON. It combines the specs already decided (input actions, UI layout) with an audit of the
rest of `Classes/` and one work order.

## 1. The rule

From `.claude/rules/code-style.md`, "Data and containers":

- **No hard-coded data in game code.** Gameplay and balance numbers, input bindings, UI layout and look, resource
  paths, lists and tables, default profile values, window and display defaults are data in `Resources/configs/`,
  read by a settings class and passed in explicitly.
- A `constexpr` holding such a value is allowed **only** as the fallback default for a missing key (the loader logs
  an error) and in unit tests. Game code never reads it directly.
- Code keeps only geometry and format constants (the `0.5` axis threshold, epsilons, degrees-to-radians), config ids,
  and defaults for missing keys.
- Settings are read by a dedicated class (`XxxSettings::FromConfig(const model::IConfigNode&)`) that keeps them in
  private fields with getters; logic never digs into a config node or `ValueMap`.
- Distances in tiles use `*_tiles` keys; code multiplies by the tile size.

## 2. Shared groundwork (used by every section below)

- **Reader:** `model::IConfigNode` (`GetValue<T>`, `GetValueOr`, `TryRead`, vectors, maps, enums by name, types with
  `FromConfig`) over `core/JsonConfigNode`. New loaders use only this, never `ConfigReader`/`ValueMap`.
- **Missing keys:** `GetValueOr(Key, Default)` logs once per config and key (`config <id>: missing key <key>, using
  <default>`), so a fallback is visible. Add a `ConfigLog` helper that the run-wide "nothing missing" check at the end
  of `--test` also reads (same idea as `ResourceStatusBook`).
- **Config ids:** every config file is reached by id through `configs/resources/configs.json` (`cfg.*`), never a path
  literal. Ids live in `core/ResourceIds.h`.
- **Shared value types:** `model::Color` from `"#RRGGBB"` / `"#RRGGBBAA"` strings or `[r, g, b, a]`; `model::Vec2f`
  from `[x, y]`; `model::ScreenAnchor` by name (`"top_left"` ...). One `FromConfig` each, unit-tested once.
- **Hot reload (later):** settings objects are values, so a Debug-only "reload configs" (F5) can rebuild them and
  re-create the current screen.
- **Validation:** a unit test loads every config through its settings class and fails on any logged missing key or
  unknown enum name (covers the ROADMAP item "validator of JSON at startup").

## 3. Input actions (done)

`Resources/configs/input/input.json` lists, per context (`menu`, `gameplay`, `editor`, `debug`) and action, the buttons (key, pad, player). Code: `model/input/` (`InputBindings`, `InputContextStack`), `InputManager`, `PlayerInputController`; scenes push their context and overlays push `menu`; HUD hotkey labels come from the bindings; tests are in `tests/unit/headless/InputActionHeadlessTests`. Bad key names and duplicate bindings are logged, never crash.

## 4. UI layout (done)

Every UI size, spacing, color, animation time and font size is in `Resources/configs/ui/` (`widgets.json`, `menus/`, `widgets/`, `hud.json`, `editor.json`, `splash.json`, `screen_layout.json`). One settings class per file (`WidgetStyle`, `MenuLayout`, `HudLayout`, `EditorStyle`, `SplashStyle` in `viewmodel/`) is created once by the `UiStyle` manager and passed in; the old `constexpr`s are logged fallbacks. Text sizes come from `text_scales`; HUD blocks name a `model::ScreenAnchor` plus an offset (`ScreenLayout::Place`); colors are `"#RRGGBB(AA)"` or palette names; widget positions come from the widget factory (see `docs/DESIGN_NOTES.md`, `docs/CONFIGS.md`). Left: `game.json` (shield bubble, effects, bonus pulse, background colors) and z-orders stay in code.

## 5. Audit of everything else in `Classes/` (2026-11-21, commit `bd00d1c`)

Line numbers are from that commit; the running UI session moves some of them. "Keep" = geometry/format constant or
an id, allowed by the rule.

### 5.1 Balance and timings

| file:line | value | target config / key |
|---|---|---|
| `scenes/GameScene.cpp:39` | `KillScore = 100` (fallback when the killed object is not a tank) | `configs/rules.json` `kill_score` |
| `scenes/GameScene.cpp:40` | `KillCoins = 10` | `rules.json` `kill_coins` |
| `scenes/GameScene.cpp:41,412` | `WinCoinsPerLevel = 50` × (level + 1) | `rules.json` `win_coins_per_level` (or per level `reward_coins`) |
| `scenes/GameScene.cpp:42-43` | result delay win 1.0 s, lose 1.4 s | `rules.json` `result_delay_win`, `result_delay_lose` |
| `scenes/GameScene.cpp:332` | banner fade 0.3 / hold 1.4 / fade 0.5 | `ui/hud.json` `banner.*` |
| `game/EnemySpawner.cpp:18` | spawn flash 0.5 s | `rules.json` `spawn.flash_time` |
| `game/EnemySpawner.cpp:22` | free-area margin 6 px | `rules.json` `spawn.free_margin_tiles` |
| `game/LevelDataLoader.cpp:12` | default wave delay 1.0 s | `rules.json` `level_defaults.wave_delay` |
| `game/LevelLoader.cpp:20` | default enemy `"Basic"` | `rules.json` `level_defaults.enemy` |
| `scenes/EditorScene.cpp:30-32` | enemies 1..40, max alive 4 | `ui/editor.json` `limits.{min_enemies,max_enemies,max_alive}` |
| `game/objects/MovableObject.cpp:25` | max sub-step 8 px | keep (simulation step, geometry) |
| `game/objects/MovableObject.cpp:29` | default corner assist = tile/3 | already JSON `corner_assist`; default → `rules.json` `movement.corner_assist_tiles` |
| `game/objects/MovableObject.cpp:32-35` | turn 0.12 s, ease 2.0, anim speeds 1.0/1.5 | tank config `turn_time`, `turn_ease`; anim speeds → `ui/game.json` |
| `game/objects/Tank.cpp:18` | muzzle distance 0.6 tile | tank config `muzzle_tiles` |
| `game/components/Ability.cpp:145` | ability cooldown default 10 s | fallback only (ability config `cooldown`), log when missing |
| `game/objects/TankLoader.cpp:13-15` | default weapon icon/name, primary ability `"Shoot"` | `rules.json` `weapon_defaults` |
| `game/Effects.cpp:16-19` | explosion frame delay 0.05, scale 2.0, frame counts 5/3 | `ui/game.json` `effects.*`; frame counts from the atlas (count frames) |
| `game/ObjectsFactory.cpp:23` | animation frame delay 0.15 | object config `frame_delay` (default in `rules.json`) |
| `game/objects/Bonus.cpp:26-27` | pulse 0.5 s, ×1.15 | `ui/game.json` `bonus_pulse` |
| `services/DisplaySettings.h:54` | menu FPS 60 | `display.json` `menu_fps` |
| `services/DisplaySettings.cpp:34,39` | auto window 0.9 of desktop, splash width 480 | `display.json` `auto_screen_share`, `splash_width` |
| `services/ResourceManager.cpp:21-22` | placeholder 16 px, cell 4 | keep (debug placeholder format) |
| `core/GameConstants.h:15-23` | tile 64, grid 16×11, HUD heights 112/48, design size | tile + grid → level format / `rules.json` `world.tile_size`; HUD heights → `ui/hud.json`; design size → `display.json` `design_size` (scrolling makes grid per level anyway) |
| `game/objects/Bullet.cpp:24,26` | chip depth unit tile/4, contact slack 1 px | keep (wall cell geometry) |

Already data: enemy stats, AI (`configs/ai/*.json`), buffs, upgrades costs, bullets, walls, bonuses, levels.

### 5.2 Remaining key codes

| file:line | value | target |
|---|---|---|
| `AppDelegate.cpp:69` | `KEY_F3` toggles stats | `input.json` `debug.toggle_stats` |
| `game/PlayerControls.cpp:15-28,66,74,78,124` | arrows/WASD, Space, E, Q/Tab | `input.json` `gameplay.*` |
| `ui/Widgets.cpp:300-310` | menu navigation keys | `input.json` `menu.ui_*` |
| `scenes/EditorScene.cpp:124-128` | 1-9, Tab | `input.json` `editor.*` |
| `platform/cocos/CocosKeyboardInput.cpp:43,51-70` | Cocos → `model::Key` map | stays (adapter's job); grows to the full key set |
| `ui/Hud.cpp:289,300` | `"Q"`, `"SPACE"`, `"E"` labels | from `InputBindings::GetButtons` + key display names |

### 5.3 UI constants (→ section 4 files)

| file:line | constants | target |
|---|---|---|
| `ui/Widgets.h:17-28` | 12 palette colors | `ui/widgets.json` `palette` |
| `ui/Widgets.cpp:23-33` | border 2, button height 52, overlay 640/28/12, fonts 24/40/22, grid step, decorative scale 0.55 | `ui/widgets.json` `button`, `overlay`, `fonts` |
| `ui/Widgets.cpp:69` | system font `"Arial"` | `resources/fonts.json` `font.system` |
| `ui/Widgets.cpp:91,100,443` | screen background, grid line, dim 170 | `ui/widgets.json` `palette` |
| `ui/Widgets.cpp:479-480` | gaps 20 / 24 | `ui/widgets.json` `overlay.message_gap`, `buttons_gap` |
| `ui/SettingsPanel.cpp:17-25` | title 56, button 560×48, spacing 8, offsets 40/120, padding 28, gap 24, `VolumeStep` 20 | `ui/menu.json` `settings.*` |
| `scenes/MenuScene.cpp:25-29,88,100` | fonts 84/22, button 380×52, spacing 12, overlay z 100, list offset −60 | `ui/menu.json` `main.*` |
| `scenes/UpgradesScene.cpp:21-32,83,88,97-99` | fonts, rows, pips, buy button, offsets ±12/18, pip colors | `ui/menu.json` `upgrades.*` |
| `scenes/LoadingScene.cpp:27-33,81,156-159` | fonts 84/24, min show 0.6, bar 480×16/2, step delay 0.05 | `ui/menu.json` `loading.*` (`LogSteps` keep: debug log format) |
| `ui/Hud.cpp:21-47,49-61,222,237,289-307,330` | ~25 sizes/positions, 11 colors, fonts 15/13/17/26/17, inset 20, low-health 30 % | `ui/hud.json` |
| `scenes/EditorScene.cpp:28-29,37-40,447-451` | icon fill, label font, 4 colors, toast 26 / 2.0 / 0.4 | `ui/editor.json`, `ui/widgets.json` `toast` |
| `model/EditorLayout.cpp:10-17` | padding 8, gap 6, tab 30, items 12..48, panel 280 / 0.4, 2 columns | `ui/editor.json` `layout` (pass an `EditorLayoutSettings` struct in) |
| `scenes/GameScene.cpp:44` | banner font 48 | `ui/hud.json` `banner.font` |
| `game/objects/Tank.cpp:21,133-135` | shield radius 25, three colors, 36 segments | `ui/game.json` `shield` |
| `ui/Background.cpp:19-21` | floor A/B, frame colors | `configs/background.json` |
| `scenes/EditorScene.cpp:449`, `ui/Hud.cpp:292,303,307` | outline black, width 2 | `ui/widgets.json` `palette.outline`, `label_outline` |
| `platform/SplashWindow.cpp:11-21` | title, status, font face, size divisors | `ui/splash.json` or `display.json` `splash` |
| `core/GameConstants.h:26-31`, `scenes/*:Z*` | z-orders | keep (draw order is code structure, not tuning) |

### 5.4 Resource paths

| file:line | literal | target id |
|---|---|---|
| `core/GameConstants.h:9` | `configs/resources.json` | keep (root of the id table, the one bootstrap path) |
| `core/GameConstants.h:10-11` | `configs/`, `configs/enemies/` | `resources/configs.json` folders `cfg_folder.enemies` |
| `game/ai/AiSettingsLoader.cpp:13-14` | `configs/ai/tank_ai.json`, `player_bot.json` | `cfg.tank_ai`, `cfg.player_bot` |
| `game/components/Buff.cpp:16` | `configs/buffs.json` | `cfg.buffs` |
| `scenes/EditorScene.cpp:26` | `configs/editor/palette.json` | `cfg.editor_palette` |
| `services/DisplaySettings.cpp:30` | `configs/display.json` | `cfg.display` (splash reads it before the engine: keep a bootstrap path there only) |
| `services/StringsManager.cpp:11-13` | three strings files | `configs/strings/languages.json` (see 5.5) |
| `ui/Background.cpp:23` | `configs/background.json` | `cfg.background` |
| `game/LevelLoader.cpp:41` | `configs/levels/level_<n>.json` built by code | `configs/campaign.json` list of level ids (see 5.5) |
| `game/LevelLoader.cpp:18-19`, `services/ProfileManager.cpp:15`, `platform/cocos/LegacyProfile.cpp:12-13` | storage file names | keep (storage-port names, not resources) |
| `ui/Hud.cpp:222` | frame `"player_tank"` | player tank config `portrait` |
| `game/components/Ability.cpp`/`TankLoader.cpp:13` | icon `"icon_shoot"` | `rules.json` `weapon_defaults.icon` |
| `model/EditorPalette.cpp:9` | `"erase"` icon | `editor/palette.json` `erase_icon` |
| `core/ResourceIds.h:12-23` | sound ids for bonus, wall, bullet hits, game flow | move to the configs that cause them (bonus/wall/bullet `sound_*`, `rules.json` `sounds.*`), as step 2b did for tanks |

### 5.5 In-code tables and lists

| file:line | table | target |
|---|---|---|
| `scenes/MenuScene.cpp:72-98` | main menu entries and their order | `ui/menu.json` `main.items` (`continue`, `new_game`, `upgrades`, `editor`, `custom_level`, `settings`, `quit`: ids map to commands in code; order/visibility in data) |
| `ui/SettingsPanel.cpp:85-116` | settings entries and order | `ui/menu.json` `settings.items` |
| `ui/SettingsPanel.cpp:39-44` | text size → string id | `ui/widgets.json` `text_sizes: [{ "scale":0.9, "name":"TEXT_SIZE_SMALL" }, ...]` (merge with `text_scales`) |
| `scenes/EditorScene.cpp:194-197` | editor action buttons | `ui/editor.json` `actions` |
| `services/StringsManager.cpp:19-21`, `StringsManager.h:11-16` | languages (enum + files) | `configs/strings/languages.json` `[{ "id":"en", "file":"...", "name":"LANGUAGE_NAME" }]`; `Language` enum → string id; settings cycles the list |
| `game/LevelLoader.cpp:41` | campaign = `level_1..N` | `configs/campaign.json` `levels: [...]` |
| `game/LevelLoader.h:15-22` | map tile characters | `configs/level_format.json` `tiles: { "#": "wall.brick", ... }` (the editor palette already names objects) |
| `game/components/Ability.cpp:164-165`, `Stats.cpp:17-22`, `ai/AiSettingsLoader.cpp:21-25` | name ↔ class/enum tables | keep (code registry of types configs refer to) |
| `services/DisplaySettings` | fps / window scale options | already in `display.json` |

### 5.6 Default profile and display values

| file:line | value | target |
|---|---|---|
| `services/ProfileManager.h:17-31` | coins 0, language English, sound on, FPS 60, vsync on, windowed, scale 100, HD on, smooth off, volume 100, text Small | `configs/profile_defaults.json` (read into a `PlayerProfile` by the serializer; a new profile = defaults) |
| `core/GameConstants.h:7` | player name `"PLAYER"` | `profile_defaults.json` `player_name` |
| `AppDelegate.cpp:28` | window title | `display.json` `window_title` (string id) |

### 5.7 Player-visible strings that bypass `StringsManager`

| file:line | text | target |
|---|---|---|
| `scenes/LoadingScene.cpp:61` | `"TANKS CLONE"` | `Text("GAME_TITLE")` |
| `scenes/LoadingScene.cpp:65` | `"Loading..."` | `Text("LOADING")` |
| `platform/SplashWindow.cpp:12-13` | `L"TANKS CLONE"`, `L"Loading..."` | strings file read before the engine (language from profile), or keep as the one pre-config exception |
| `ui/Hud.cpp:289,300` | `"Q"`, `"SPACE"`, `"E"` | key display names (`KEY_SPACE`) from bindings |
| `ui/Hud.cpp:339` | `"INF"` | `Text("AMMO_INFINITE")` |
| `scenes/MenuScene.cpp:57`, `UpgradesScene.cpp:65`, `EditorScene.cpp:410`, `SettingsPanel.cpp:94-109` | `": "`, `" / "`, `"%"` glued in code | format strings in the strings file (`"HUD_SCORE_FMT": "Score: {0}"`) and a small `Format(Id, Args...)` |
| `game/objects/Tank.cpp:218` | `"Player"/"Enemy"/"Neutral"` | not shown to the player (config override): keep |

## 6. Work order

One order for all of it. Size: S ≈ under half a day, M ≈ a day, L ≈ several days.
Status 2026-11-21: steps 2-5 are done (commits `aea6f4d`, `5f16bda`, `44a37cf`); step 1 is partly done (see below).

1. 🔧 **Groundwork** (M): `GetValueOr` logging + `ConfigLog`; `model::Color` / `Vec2f` / `ScreenAnchor` `FromConfig`;
   every config path literal → `cfg.*` id (5.4); config validation unit test. Blocks everything below.
   Done: `model::ConfigFields` (defaults kept, missing paths recorded and logged by the loader), colors as
   `[r, g, b, a]`, `EnumFromName(ScreenAnchor)`, `cfg.input`. Left: `cfg.*` ids for the other config paths
   (`configs/ui/` is still read as a folder), a shared `ConfigLog`.
2. ✅ **Input actions** (M): `configs/input.json`, `InputBindings`, `InputContextStack`, `InputManager`,
   `ActionListener` nodes (scenes push their context, overlays push `menu`), the adapter converts key codes to
   buttons, hold-to-fire, F3 in `debug`, editor keys, HUD hotkey labels from the bindings, tests of 3.4.
3. ✅ **Text sizes** (S): `TextScales` from `ui/widgets.json`, `TextSize` in the profile and settings. Left: the
   size names (`TEXT_SIZE_*` ids) are still a switch in `SettingsPanel`.
4. ✅ **Aspect ratios / HUD anchors** (M): `model::ScreenLayout`, `ScreenAnchor`; the top strip and player panel
   anchors come from `ui/hud.json`; scene fades keep the design offset (`FadeTransition`).
5. ✅ **`configs/ui` files and layout classes** (L): `widgets.json`, `menu.json`, `hud.json`, `editor.json`,
   `splash.json` with `WidgetStyle`, `MenuLayout`, `HudLayout`, `EditorStyle` (+ `EditorLayoutSettings`),
   `SplashStyle` in `viewmodel/`, loaded by the `UiStyle` manager. Left: `game.json` (shield bubble, effects,
   bonus pulse, background colors) and the z-orders stay in code.
6. **Strings** (S-M): 5.7 literals to string ids, format strings, `languages.json` (5.5). After 5 so labels are
   touched once.
7. **Menus and lists as data** (M): main menu, settings entries, editor actions, campaign list, level tile chars
   (5.5). After 5 and 6.
8. **Balance and rules** (M): `configs/rules.json` + `RulesSettings` (5.1), remaining sounds into data (5.4 last
   row). Independent of 2-7; can run in parallel with them (touches game code, not UI).
9. **Profile and display defaults** (S): `profile_defaults.json`, window title, menu FPS, auto share (5.6).
10. **Sweep** (S): grep for `constexpr float|int`, color literals, `"...json"`, `KeyCode::` in `Classes/`; every hit
    is a fallback default (logged), a test value or a "keep" from section 5. Update this document's tables to done.

Tests per step: unit tests for each settings class (defaults when a key is missing, values when present, logged
miss); `--test=menu` for steps 2-7 and 9; `--test` for 1 and 8.
