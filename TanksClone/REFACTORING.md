# TanksClone refactoring log

Short history of stages 1-4 (names are old: current rules are in `.agents/rules/`, the plan is in `ROADMAP.md`; since then namespaces are `game::model` / `game::view::cocos`, singletons became managers in `GameContext`, `unique_ptr` became `TUniquePtr`/`THandle`, `GameObject` became `GameObjectState`).

- **Stages 1-2 (bugs, architecture):** fixed UB (delete through a base without a virtual destructor, update after destroy, null `CommandsManager`); all code in `namespace game`; macros to `constexpr`; objects owned by the factory with non-owning handles; data-driven `createFromConfig`; input commands delivered every frame, and a command with a type but no name goes to every object of that type.
- **Stage 3 (game, menu, editor):** screens Loading -> Menu -> Game / Upgrades / Settings / Editor; bullets, damaged walls, bonuses, tank AI, waves from `E` spawn points; levels in JSON; profile saving and upgrades.
- **Stage 4 (extensible content):** `Stats` (final = (base + sum of `add`) x product of `mul`), `Buff`, `Ability` (types `Shoot`, `Buff`; first ability is the main one on Space, the rest on `E` or random for AI), enemies as `configs/.../<Id>.json` found by `EnemyCatalog`, spawners and waves in the level JSON (format: `docs/LEVEL_FORMAT.md`).
- **Extending:** new ability = class derived from `Ability` + one row in `Ability.cpp`; new buff = a buff config; new stat = `StatType` value + name in `Stats.cpp`; new enemy class = `EEnemyType` value + name in `ObjectEnums.cpp`; new enemy = one config file.
