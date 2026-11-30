# TanksClone refactoring log

Short historical log of stages 1-4. Names may be outdated: current rules are in `.agents/rules/`, the plan is in `ROADMAP.md`. Since then: namespaces are `game::model` / `game::view::cocos`, singletons became managers in `GameContext`, `unique_ptr` became `TUniquePtr`/`THandle`.

## Stages 1-2: bugs and architecture
- Fixed: UB deleting through a base without a virtual destructor, `update` after the object was destroyed, `nullptr` dereference in `CommandsManager`, ambiguous `GameCommand()`/`addCommand()` overloads, `CMakeLists.txt` listing a missing file.
- All code in `namespace game` (was `cocos2d` through `NS_CC_BEGIN`). Macros (`FACTORY`, `COMMAND`, `UP_DEGREES`, ...) replaced with `constexpr` and `getInstance()`; string paths in `GameConstants.h`.
- Renamed `I*Object` classes (they were not interfaces) to `GameObject`/`PhysicsObject`/`MovableObject`; enums became `EObjectType::Vehicle` style; empty enums removed.
- Ownership: the factory owns objects and hands out non-owning pointers; `findObject` and `forEachObject` replaced the `getObjects*()` accessors.
- Data-driven factory: `createFromConfig` with `position_normalized` and `move_animation`; JSON string ids; fixed `frames_coun` → `frames_count` and `scale` (JSON gives DOUBLE, the code checked FLOAT). 8 setter classes became a function table.
- `ConfigReader` without WinAPI (`FileUtils::listFilesRecursively`, `/` paths).
- Input: all commands delivered every frame (was one per 20 ms); a command with a type but no name goes to all objects of that type; releasing the last key while another is held keeps the tank moving in the remaining direction.
- Dead code removed (`LoadingScene`/`MenuScene` template copies, `ObjectTypes.cpp`, `registerPlayerKeyAction`, `ValueToStringMap`, audio blocks in `AppDelegate`).

## Stage 3: game, menu, editor
- Screens: Loading → Menu → Game / Upgrades / Settings / Editor; `Widgets.*` for buttons, panels, dialogs (mouse and keyboard).
- Gameplay: `Bullet`, `Wall` (damage stages), `Bonus` (ammo, repair), `Tank`, `Effects`, `AudioManager`; `TankAi` (`Wander`, `Hunter`), `EnemySpawner` waves through `E` spawn points.
- Maps: `Resources/configs/levels/level_N.json`, 16×11 characters (`# S W` walls, `P` player, `E` spawn, `A R` bonuses) plus an `enemies` block. The editor saves `custom_level.json` to the writable folder (no coins or progress for it).
- Saving: `ProfileManager` (`profile.plist`: coins, record, levels, upgrades, language, sound); upgrades in `configs/upgrades.json` + `UpgradeManager`.

## Stage 4: extensible enemies, abilities, buffs, spawners
- `Stats` (`StatSet`, `StatModifier`): MaxHealth, Damage, Armor, Speed, ReloadTime, MaxAmmo; final value = (base + sum of `add`) × product of `mul`.
- `Buff` (`BuffCatalog`, `BuffSet`, `configs/buffs.json`): duration or permanent, stat modifiers, invulnerability; applied by abilities, bonuses and upgrades (upgrades are permanent buffs `upgrade_<id>`).
- `Ability`: types `Shoot` and `Buff`; listed in the tank config's `"abilities"` (first = main on Space, rest on `E` for the player or random for AI).
- Enemies: `EEnemyType` is a class (Light / Medium / Heavy / Boss); a specific enemy is `configs/enemies/<Id>.json` (stats, `abilities`, `buffs`, `ai`, `enemy_type`, `score`, `coins`, `color`, `name`), found automatically by `EnemyCatalog`, no code changes.
- Extending: new ability = class derived from `Ability` + one row in `Ability.cpp`; new buff = entry in `buffs.json`; new stat = `StatType` value + name in `Stats.cpp`; new enemy class = `EEnemyType` value + name in `ObjectEnums.cpp`.
- Level format: spawners `E` and `1`-`9` (`"spawners": { "1": { "enemies": ["Boss"] }, "E": { "types": [...], "exclude": [...] } }`); `"waves": [ { "delay", "max_alive", "interval", "spawns": [ { "spawner": "E", "count": 5 } ] } ]`, the next wave starts when the previous one is destroyed; without `waves` the simple `"enemies": {total, max_alive, ...}` form (written by the editor) applies. Complex example: `level_6.json`.
