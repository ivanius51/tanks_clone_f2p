# Level format and editor

A level is one JSON file. Built-in levels are `configs/levels/campaign/level_N.json`, registered as `cfg.level.N` and played in the order of `configs/levels/campaign.json` (`cfg.campaign`: `{ "levels": ["cfg.level.1", ...] }`, read by `model::CampaignList`); the editor saves the player's level as `custom_level.json` through the storage port (`ports/IStorage`). Code: `game/LevelLoader.*`, `game/LevelDataLoader.cpp`.

## Keys

| Key | Required | Meaning |
|---|---|---|
| `name` | yes | String id (`LEVEL_1`) or plain text |
| `tileset` | no | Atlas key from `configs/resources/atlases.json` (`field`, `desert`) |
| `ally` | no | `true`: an AI ally tank is called beside the player when the level starts (`LevelSimulation::SpawnAlly`; levels 5-6) |
| `seed` | no | Non-negative integer that seeds the generated look of the level (tile variants); absent = the run seed plus the level number |
| `music` | no | Track id from `configs/music.json` / `resources/sounds.json` |
| `rows` | yes | 11 strings of 16 characters (`GridRows` x `GridColumns`), one character per tile |
| `enemies` | one of | Simple form: `{ "total", "max_alive", "spawn_interval", "types": [enemy ids] }` |
| `spawners` + `waves` | one of | Advanced form. `spawners`: one character -> `{ types, enemies, exclude_types, exclude }`. `waves`: `[ { delay, max_alive, interval, spawns: [ { spawner, count } ] } ]` |
| `ai_features` | no | `{ feature: bool }` switches (`dodge`, `lead_shots`, ...), applied over the AI profile, enemy config and difficulty |
| `script` | no | Scripted scene (`model::Script`): `actors` (`"a": "enemy#1"`) and `steps` (`wait`, `move_to`, `move_by`, `face`, `line_up`, `shoot`, `caption`, `until`, camera steps (`camera_zoom`, `camera_focus`, `camera_move`, `camera_reset`), `lock_input` / `unlock_input`, `command`, and setup steps `set_health` (share), `buff` (id), `tactic` (name), `end_level` (`win` or `lose`), `lock_input` / `unlock_input` (`true`; the player's keys stop and are released, `Pause` still works; the script's end unlocks), and camera steps `camera_zoom` (factor on the normal map scale, 0.25-4), `camera_focus` (`player` or an actor, followed while it moves), `camera_move` (a cell `[x, y]`) and `camera_reset` (back to the player and zoom 1), each with `seconds` (0 = at once) and `blocking` (default true: the next step waits for the transition); `until` also takes `kills>=N`, `defeated>=N`, `pickups>=N`, `wave>=N` and `player.in_area:x,y,w,h`) |
| `objects` | no | `[ { "config": "cfg.x", "cell": [x, y], "name": "crate" } ]`: sparse objects, spawned by `GameScene::BuildLevel` after the rows; the editor places them on its Objects layer |
| `points` | no | `{ "a": [4, 2] }`: invisible named cells that spawners and script steps will link to; the editor adds, selects, renames (names from `point_names` in `configs/editor/palette.json`) and erases them on its Points layer |
| `ground` | no | Floor rows, same size as `rows`, one character per cell from the legend's `ground` list (`.` = plain). Roads and mud change the driving speed and whether tanks leave marks (`model::GroundMap`, `GroundManager`); drawn tinted in the background |
| `fog_of_war` | no | `{ "enabled": false, "vision_tiles": 7, "show_initial_walls": true }`. Read, kept and written; nothing draws it yet (plan step 4) |
| any other key | no | Kept as is (`LevelData::Extra`) and written back, so an older editor never destroys newer data. Only top-level keys are kept |

## Saving

`LevelLoader::ToJson` calls `LevelDataLoader::WriteLevel`, which writes every `LevelData` field (name, music, tileset, fog_of_war, rows, enemies, spawners, waves, ai_features, script, then unknown keys) through the engine-free `model::LevelJsonWriter`. Layout is stable so git diffs stay small: tabs, keys in the order above (nested keys sorted), one map row per line, short objects and arrays on one line. `waves` is written only when the level has its own (a level whose single wave is the one made from `enemies` stays in the simple form). `LevelLoader::HasOwnPools` tells the editor not to replace `EnemyIds` of a level with its own spawners or waves. Limits: a float is written in its shortest form and `1.0` in an unknown key may come back as `1`; an empty array in an unknown key comes back as `{}`. The shipped level files are in this layout (a unit test checks that each equals what the editor would save), so a first editor save changes nothing but the edit. Nested keys follow a fixed order (`total`, `delay`, `max_alive`, `interval`, ..., `spawner`, `count`, ...), then sorted; an object or array that fits in 110 characters stays on one line. Numbers are never written in exponent form.

## Legend (characters in `rows`)

One table, `configs/levels/legend.json` (`cfg.level_legend`), read by `model::LevelLegend` (engine-free, `model/LevelLegend.*`) and held by `LevelLegendManager`. `LevelLoader::Validate`, `LevelLoader::BuildPathGrid`, the `GameScene` spawn code and the editor palette all read it, so a new object is a data change only. Entry keys:

| Key | Meaning |
|---|---|
| `tile` | One character, or several (`"123456789"`) sharing the entry |
| `role` | `empty`, `wall` (spawned from `config`, tileset frame applied), `building` (a hollow wall of `size` 2 or 4 tiles that wears down from any side; `K`, `L`), `prop` (any object from `config`), `pickup` (`config` lies in a supply crate), `crate` (crate with a random pickup), `player`, `spawner` |
| `config` | Object config id (`cfg.*`); required for `wall`, `prop`, `pickup`; gives the editor picture and scale |
| `size` | Tiles per side of a `building` (2 or 4) |
| `frame`, `scale` | Editor picture for entries without a config (player, spawners) |
| `pass` | Path grid: `open` (default), `breakable` (shot apart), `blocked` |
| `unique` | At most one on a map (`H`); the player start is always exactly one |
| `is_base` | Destroying it loses the level |
| `default` | The default spawner used by the simple `enemies` form |

The legend also has a `ground` list for the floor layer: `{ "tile": "=", "name": "GROUND_ROAD", "tint": [r,g,b], "speed_scale": 1.5, "leaves_marks": false }`. `speed_scale` multiplies a tank's speed while it drives over the cell, `leaves_marks: false` stops its track and wheel marks, `tint` colours the ground tile. `blocks_movement: true` makes the cell impassable for tanks unless they have the buff named in `passable_with` (water uses `amphibious`). Floor characters must differ from the `tiles` characters. `frame` names the tileset art (`floor_road` is drawn from `floor_road_1` / `floor_road_2`, present in every tileset atlas, made by `reference_assets/tools/floor_art.py`). `conceal_sight_tiles`, `conceal_reveal_time` and `conceal_opacity` make a cover cell (forest): a tank standing there is fainter, and enemy AI sees it only within that many tiles until `conceal_reveal_time` seconds after it shoots.

Current characters (see the file for the truth):

| Char | Role | Object config | Pass |
|---|---|---|---|
| `.` | empty (also the eraser) | none | open |
| `#` / `W` | wall: brick / wood | `wall_brick` / `wall_wood` | breakable |
| `S` | wall: stone | `wall_stone` | blocked |
| `H` | base wall (unique, `is_base`) | `wall_base` | breakable |
| `X` | tank wreck | `level_wreck` | breakable |
| `P` | player start | player tank | open |
| `E` | default enemy spawner | marker | open |
| `1`-`9` | numbered spawners with their own pools (hand-written, not in the palette) | marker | open |
| `M` | mine | `level_mine` | open |
| `F` | fuel barrel | `fuel_barrel` | breakable |
| `A` / `R` | ammo / repair pickup | `bonus_ammo` / `bonus_repair` | open |
| `C` | supply crate | `crate` | breakable |
| `K` / `L` | building 2x2 / 4x4 tiles | `building_city_2` / `building_city_4` | breakable |

An unknown character is rejected (`LEVEL_ERROR_TILE`). The code keeps only `namespace tiles` (`Empty`, `Brick`, `Stone`, `Wood`, `PlayerSpawn`, `EnemySpawn`, `Ammo`, `Repair`) for maps it builds itself (editor start map, tests); a unit test checks they exist in the legend.

## Custom library

`model::CustomLibrary` (engine-free) keeps what the player made, through `ports/IStorage`: the index `custom_library.json` (`levels`: ids, `campaigns`: `id`, `name`, `levels`, `completed`, `coins`) and one `level_<id>.json` per custom level (same format as above). Ids are lowercase letters, digits and `_`. Removing a level takes it out of every campaign; changing a campaign's level list resets its progress. The older single slot `custom_level.json` still exists for the current editor.

## Editor

- Scene: `scenes/EditorScene.*`. The palette comes from `configs/editor/palette.json` (`tabs`: walls, units, bonuses, tools; `entries`: `tab`, `tile`, `name`, optional `icon: erase`). Picture and scale come from the legend entry of the tile. Parsed by `model/EditorPalette`; a tile must be one character present in the legend and its tab must exist.
- Layout and colours: `configs/ui/editor.json` (`layout`, `limits`, `colors`) via `viewmodel/EditorStyle`.
- Saving: `LevelLoader::ToJson` then storage as `custom_level.json`; the game loads it as the config id `custom_level`.

## Rules for a valid level

- Exactly 11 rows of 16 characters, only legend characters.
- One `P`, at least one spawner, at most one `H`.
- Every enemy id in `types` exists in the enemy catalog.
- The player must have a free path (`LEVEL_ERROR_BLOCKED` otherwise).
