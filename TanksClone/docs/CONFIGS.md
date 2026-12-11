# Configs

All game data lives in `Resources/configs/` as JSON (rule: no hard-coded data in game code, see `.agents/rules/code-style.md`). Keys are `snake_case`. Level format: `docs/LEVEL_FORMAT.md`.

## How configs are found

- `ConfigReader::ReadObjectConfigs("configs/")` loads every file recursively at start. The id of a file is its path relative to `Resources/` (`configs/objects/movables/tanks/enemies/Basic.json`).
- `configs/resources/configs.json` maps short ids (`cfg.wall_brick`) to paths; code asks `ResourceManager::ResolvePath(id, ResourceKind::Config)` with a constant from `core/ResourceIds.h` (`ids::configs::*`). Other sections: `atlases.json` (also `default_tileset`), `images.json`, `sounds.json`, `fonts.json`; `configs/resources.json` is only the index of these tables.
- Rule (done, 2026-11-23): code and JSON refer to a config by id, never by a raw path. Ids written inside JSON (`pickup`, weapon/ability `bullet`, `summon`, `split_into`, gallery `config`/`level`, palette/legend `config`) are resolved with `config_refs::ResolveName` (`services/ConfigRefs.h`). Moving a file only edits its registry line.
- Groups are registry prefixes, not folder scans: `cfg.enemy.*` (`EnemyCatalog`; the enemy id is the file name, so it is unique; `cfg.spawned.*` is not an enemy), `cfg.level.N` (campaign levels; the play order is the explicit list `levels/campaign.json`, `cfg.campaign`), `cfg.ui.*`, `cfg.strings.*`, `cfg.test.*`, `cfg.test_level.*`. A new enemy or level = a file + one registry line.
- Checks: unit tests (every registered file exists, every config file is registered, every `cfg.` string inside JSON resolves, every `ids::configs::All` id resolves) and `python tools/clang_check.py` (no quoted `"configs/` literal in `Classes/` outside `ResourceIds.h`, `GameConstants.h` and `tests/`).
- Bootstrap: `ConfigsFolder` and `ResourcesConfig` (`core/GameConstants.h`) are the only paths in code; `UiStyle` is created after `ResourceManager` and reads all configs once (`ReadObjectConfigs` skips ids already loaded).

## Target folders

An id is the path without `.json` (`objects/spawnables/walls/brick`).

| Folder | Holds | Read by |
|---|---|---|
| `resources/` | id -> file registry (atlases, images, sounds, fonts, configs) | `ResourceManager` |
| `levels/` | `campaign/level_N.json`, `generated/`, `test/` fields; `campaign.json` (play order), `legend.json` (map characters), `background.json` (background variant weights) | `LevelLoader`, level builder |
| `test/` | `galleries/` (showcase scenes), `vehicles/` (test tanks: `"extends": "cfg.enemy.X"` plus the keys the test changes) | tests, `--showcase` |
| `objects/spawnables/` | things a level map or editor places: `walls/` (brick, stone, wood, base), `props/` (crate, fuel_barrel, level_mine, level_wreck) | `ObjectsFactory` |
| `objects/movables/` | `tanks/` (player, `enemies/`, `spawned/`), `projectiles/` (bullets, mine) | `ObjectsFactory`, `EnemyCatalog` |
| `objects/weapons/` | one file per weapon (`cfg.weapon.<id>`): bullet, reload, burst, icon, muzzle flash, sound. A tank lists ids: `"weapons": ["cannon", { "id": "shotgun", "locked": true }]`; the name key is `WEAPON_<ID>` unless the file has `name` | `TankLoader` |
| `objects/pickups/` | bonuses (`bonus_*`), the contents of crates and drops | `ObjectsFactory` |
| `balance/` | numbers: drops, difficulty, death_penalty, buffs (incl. side-hit debuffs), tank_corpse, `objects/` | managers, `model` books |
| `progression/` | upgrades, achievements | `UpgradeManager`, `AchievementManager` |
| `ai/` | enemy profiles, bot settings and presets, utility tables | `AiSettingsLoader`, tools/tune_*.py |
| `looks/` | looks and effects: effects, tank_look, tank_states, depth_look, weather, buff_looks (buff icons, side-hit sparks), upgrade_tree, render_layers, `objects/` | `Effects`, `TankLook`, view code |
| `ui/` | `hud`, `screen_layout`, `splash`, `editor`, `widgets` (shared colors); `menus/`, `views/`, `widgets/`, `animations/` | `UiStyle`, `LayoutWidget` |
| `input/`, `strings/` | key bindings; texts and `languages.json` | `InputManager`, `StringsManager` |
| `editor/` | palette, tile_merge, light/effect editor, `ai_catalog` (descriptions of utility inputs), `dev` (dev_resources_root, upgrade icon picker) | `EditorScene`, editors |
| `audio/` | `music` (track lists), `music_rules` (fades, volumes), `credits` | `MusicManager`, credits |
| `platform/` | `display` (window defaults), `frame_sizes`, `loading` (loader and tick time budgets) | `DisplaySettings`, `ConfigReader::GetLoadingConfig` |

Rules:
- One file = one concern. An object file holds its schema (`object_type`, `node_type`, `texture_path`, `zorder`) and a `look` id; numbers go to `balance/`, frames, colours and effects to `looks/`.
- A file that is not an enemy never sits under the enemy scan folder (`spawned/` is not spawnable).
- Documentation lives here and in `docs/`, not in README files next to the configs.

## Object types (`object_type`)

| Type | Class | Examples | Notable keys |
|---|---|---|---|
| `Wall` | `Wall` | brick, stone, wood, base, crate, fuel_barrel, level_wreck, tank_wreck | `cells`, `cell_health`, `destroyable`, `drop_table`, `blast_radius_tiles`, `hit_effect`, `contents` |
| `Bullet` | `Bullet` | bullet*, mine, level_mine | `speed`, `damage`, `team`, `bounces`, `lobbed`, `range_tiles`, `blast_radius_tiles`, `edge_effect`, `fade_effect` |
| `Bonus` | `Bonus` | bonus_* | `bonus_type` (Ammo, Repair, Buff, Coins), `amount`, `buff`, `lifetime`, `pickup_effect` |
| `Vehicle` | `Tank` | player, enemies | stats, `abilities`, `ai`, `drop_table`, `phases`, `split_*`, turn keys |

## Where a key lives (split files, 2026-11-23)

| Subject | Schema / list | Balance (numbers) | Look |
|---|---|---|---|
| Walls and props (brick, stone, wood, base, crate, fuel_barrel, level_wreck, tank_wreck) | `objects/spawnables/...`: `object_type`, `node_type`, `texture_path`, `tileset_frame`, `zorder`, `scale`, `destroyable`, `cells`, `base`, plus `look` and `balance` ids | `balance/objects/<name>`: `cell_health`, `drop_table`, `blast_*`, `lifetime_seconds` | `looks/objects/<name>`: `hit_effect`, `debris_*`, `edge_bleed_opacity`, `break_blast`, `color` |
| Tanks, projectiles, weapons, pickups, level_mine | `objects/...`: schema (`object_type`, `texture_path`, `atlas`, `layer`, collision, `scale`, `ai`, `abilities`, `weapons`, `bullet`, `bonus_type`, `buff`) plus `look` and `balance` ids | `balance/objects/<tanks|projectiles|weapons|pickups|props>/<name>`: health, damage, armor, speed, turn times, reload, score, coins, drop_table, ranges, chips, amounts | `looks/objects/<same>/<name>`: effects, sounds, muzzle_flash, icon, move_animation |
| Tank look | - | `balance/tank_corpse`: `corpse_health`, `overkill_share` | `looks/tank_look` (lamp, cracks, smoke, wreck colours and pieces) |
| Side hits | - | `balance/buffs` (side_hit_slow, side_hit_stop) | `looks/buff_looks`: `side_hit_stop` `effect`, `effect_interval` (sparks while stopped) |
| Music | `audio/music`: track lists | `audio/music_rules`: fades, intense rules, volumes | - |
| Upgrades | `progression/upgrades`: id, cost, modifiers, requires | same | `looks/upgrade_tree`: per upgrade `branch`, `step`, `icon` |
| Buffs | `balance/buffs`: id, duration, modifiers | same | `looks/buff_looks`: per buff `icon`, `icon_color`, optional `effect` |

Tank files: `move_animation` is `"vfx.<id>"` (like `sound_armor`: `"sfx.hit_armor"`); the definition (`frames`, `count`, `delay`) is that id in `looks/effects`. Effect ids (`hit_effect`, `edge_effect`, `fade_effect`, `pickup_effect`) were already ids into `looks/effects`.

`ConfigReader` merges the `look` and `balance` parts and an `extends` base object into every config it loads into an object's values (keys in the object file win). A missing upgrade tree node or buff look is logged. Loader and tick time budgets are in `platform/loading.json`; `resources.json` is only the index of the resource tables.

## Widget files (`ui/widgets/<name>.json`, 2026-11-23)

One widget = one file, registered as `"cfg.widget.<name>"` in `resources/configs.json` (the prefix is a group: a new widget is a file plus a registry line). `WidgetFactory` / `LayoutWidget` (`ui/`) build it; `model::widget_layout::Arrange` (engine-free) places the children, so the layout re-flows whenever a text, an icon, the size or the text size changes.

| Key | Meaning |
|---|---|
| `layout` | `stack` (children centred, default), `row`, `column` (group centred, fixed `gap`), `anchor` (each child pinned to `anchor` [0..1, 0..1] of the inner area plus `offset`) |
| `size` | fixed width/height; 0 on an axis = as big as the content; `min_size`, `padding` [x, y] |
| `main_align`, `cross_align` | `start` (left/top), `center`, `end` |
| `scale_with_text` | sizes follow the player's text size (labels always do) |
| `on_click` | command id handed to the owner's command handler |
| `children` | list of parts, see below |

Child keys: `type` (`label`, `icon`, `rect`, `ring`, `spacer`, `widget` + `widget` id), `id` (the name the owner finds it by), `text` / `text_key`, `font_size`, `decorative`, `text_color`, `frame`, `size`, `anchor`, `offset`, `fill_parent` (takes the inner size, ignored when measuring), `fill` / `border` (a shared color name from `widgets.json` "colors", or `[r, g, b, a]`), `border_width`, `shrink` (a text wider than its room shrinks to fit), `max_width` (design px: a label never gets wider, it shrinks to fit), `min_scale` (smallest shrink; below it the text is cut with `...`), `max_chars` (a longer text is cut with `...`; `GetText` returns what is shown, the full text is kept and re-fitted on resize), `wrap` (a label breaks into lines at the width its container gives it). Code can append nodes it made (buttons) to a widget (`AppendNode`), hide a child (`SetPartVisible`: no room, no gap) and replace the gap (`SetGap`). `ring` is a circular arrow (`size` = diameter, `border_width` = line, `fill` = color). Shipped: `button`, `keycap`, `icon`, `switch_bar`, `overlay` (+ `overlay_buttons`), `control_hints` (+ `hint`, `hint_pair`), `settings_panel` (+ `settings_buttons`), `main_menu` (+ `menu_buttons`). Editor-ready extensions (2026-11-23): layout `grid` with `columns` (equal cells, left to right then down, hidden cells take no room); child `grow` (share of the main-axis room the siblings leave: a header row pushes its handle to the far end), `stretch` (takes the whole cross-axis size), `opacity` (0..1, for dimmed/inactive states); code can dim a part (`SetPartOpacity`) and recolour a rect or ring by shared color names (`SetPartColors`, e.g. selected tab or tile). Shipped for the editor mockup (docks with tabs and a collapse handle, list rows, context menu, palette tiles): `tab`, `tab_row`, `collapse_handle`, `dock` (+ `dock_header`, `dock_body`), `list_item`, `menu_item` (+ `keycap` for its shortcut), `menu_separator`, `context_menu`, `tile`, `tile_grid`. Upgrades screen: `upgrade_node` (+ `upgrade_badge`), `upgrade_panel` (+ `upgrade_texts`, `upgrade_buttons`), `upgrade_box_title`. Child keys `pivot` (anchor layout: the child's own point that sits on the anchor, so a caption hangs below its node) and `radius` (rect corner radius; a large value makes a pill). Child type `bar` (progress bar: `back` = track color, `fill` = filled share color, `size`; code sets the share with `SetPartFraction` and recolours with `SetPartFillColor`; `anim_time` = seconds a full bar takes to follow a new value, 0 = jump; `trail` + `trail_delay` = a color showing the lost share that drains after the delay; the first value shows at once): `hud_health_bar`, `hud_ammo_bar`, `hud_reload_bar`, `hud_enemies_bar` (their sizes and fonts live in the files; hud.json keeps only their positions). Child state keys `visible`, `rotation` (degrees), `scale` (not for labels and icons, which scale by font size and box) and `z` (draw order among siblings). A widget file may have a `variants` block (`{"compact": {"gap": 2, "children": {"icon": {"size": [20, 20]}}}}`): `UiStyle::SetWidgetVariant(name)` + `ReloadWidgets()` read the file again with that variant's layout keys and per-child keys (children by id) laid over the base; `LayoutWidget::ReloadAll()` rebuilds the widgets on screen. `WidgetDef::ToConfig()` writes a widget back as JSON (only non-default keys, variants kept) and reading it again gives the same widget (unit test over every widget file). Items of a tab row, dock body, menu and tile grid are appended by code (`AppendNode`); the panel scroll view, text fields, sliders, checkboxes and a minimap are not widget files yet (they need Cocos input widgets, editor plan step 6).

## Adding a language (config only)

1. Copy `strings/english.json` to `strings/<name>.json` and translate the values (every key; a missing key falls back to the default language and is logged).
2. Add `"cfg.strings.<name>": "configs/strings/<name>.json"` to `resources/configs.json`.
3. Add `{ "id": "xx", "name": "<own name>", "strings": "cfg.strings.<name>" }` to `strings/languages.json` (`id` is what the profile stores; the Settings option cycles through this list in order). Optional `"fonts": { "decorative": "font.id", "plain": "font.id" }` (ids from `resources/fonts.json`) when the default fonts lack the letters.

Startup logs missing keys and characters no font can draw (`GlyphCoverage`); unit tests check both. An unknown saved language falls back to `default`.

## Plan

Steps: 1 docs, 2 legend into data, 3 id layer, 4 move files, 5 split mixed files (done), 6 shared base classes (open).