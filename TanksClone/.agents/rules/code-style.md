# Code style

Read when: writing or reviewing C++. Layout, spacing, brace placement and indentation are enforced by `.editorconfig` and `.clang-format`: run the formatter, do not hand-fix or restate them. Not enforced, so still required: braces on every scope (even one-line `if`/`for`/`while`), no macros, no commented-out code.

## Naming (Unreal style)
- `PascalCase`: types, enum values, functions, fields (no `m` prefix), locals, `constexpr` constants. Namespaces `lowercase`. Template parameters and template classes take the `T` prefix (`TObject`, `TArray`; the file has the class name).
- **MVVM layer suffixes (never rely on namespaces alone to distinguish layers):**
  - Model (`game::model`): plain domain name (`GameObject`, `TankComponents`, `AmmoStore`).
  - ViewModel (`game::viewmodel`): per-object display state takes `*State` (`GameObjectState`); other types take a role noun such as `*Def`, `*Layout`, `*Style`, `*Colors`, `*Metrics`, `*EditSession`.
  - View (`game::view::cocos`): `*View` suffix (`VehicleView`, `WallView`).
  - Ports (`game::ports`): `I*` interface (`IAudioOutput`, `IStorage`), concrete adapter named after platform (`CocosAudioOutput`).
- Parameters `In` prefix; output references `Out`. Booleans `b` prefix; query methods `Is/Has/Can/Should`.
- Fields are `private` with `GetX()`/`SetX(InValue)`; setters keep values in range. Data structs (no behavior) have public `PascalCase` fields.
- A name does not repeat its type: use the role (`Player`, `OwnerTeam`, `MoveSpeed`).
- File-level globals in an anonymous namespace: `G` prefix. Engine virtual overrides keep engine names (`update`, `init`, `onEnter`).
- File = main class name (`GameObject.h`, `GameObjectState.h`, `VehicleView.h`). JSON keys `snake_case`.

## Flow
- Initialize declarations with braces, `int X{ 1 };`, not `=` (checked by `tools/check_brace_init.py`; a value with a lambda body may keep `=`).
- Keep logic flat: guard clauses with early `return`/`continue`, no `else` after them; extract a small named function when a block goes deep.

## Namespaces and includes
- Layers: `game::model`, `game::viewmodel`, `game::ports`, `game::view::cocos`; unmigrated code stays in `game`. Forward declarations go in the owning namespace.
- No file-level `USING_NS_CC`; write engine types in full. `using namespace X` only inside a `.cpp` or function, never in a header.
- Each file includes what it uses and never relies on `Pch.h`; a `.cpp` does not repeat its own header's includes. Order: own header, `<std>`, `<system>`, engine, project (blank line between groups, each sorted). Prefer forward declarations in headers.
- New files reach `.vcxproj` / `.vcxproj.filters` through `verify.ps1` (`sync_vcxproj.py`); never edit them by hand.

## Data
- Nothing tunable is hard-coded: balance, input bindings (`configs/input.json`), UI (`configs/ui/*.json`), resource ids (`configs/resources.json`), tables and defaults are JSON read by a settings class (`FromData`/`Load`) into fields with getters. A `constexpr` copy is allowed only as a missing-key fallback (log an error) and in unit tests.
- Distances in config are in tiles (`*_tiles`). Configs by registry id only (`cfg.*`, `core/ResourceIds.h`), no `"configs/` literal. Loaders read through `model::IConfigNode`, never a JSON type.

## Containers and templates (`Classes/templates/`, usage in `templates/README.md`)
- No `std::vector`/`map`/`unordered_map`/`set`, `shared_ptr`, `unique_ptr` in game code. Use `TArray` (pmr arena param), `TMap` (sorted, stable order), `TSet`, `TSmallArray<T,N>`, `TEnumArray`, `TEnumFlags`, `TObjectPool`, `TRingBuffer`, `TSlotMap` + `TEntityHandle`, `THandle<T>` (`MakeHandle`), `TUniquePtr`. `TArray<bool>` is forbidden (use `uint8_t`). Call `Reserve` when the size is known.
- Callbacks: `TFunctionRef` for call-only, `TFunction<Sig,N>` for stored (never heap), `TDelegate`/`TMulticastDelegate` for object+method. No `std::function` outside `tests/` and `templates/`.
- Strings: read as `std::string_view`; stored, compared or key names are `FPersistentString` (ids, configs) or `FTransientString` (per level, flushed at level start). Never store a `string_view`. Keep `std::string` only at the Cocos boundary, UI texts, paths and editor-edited defs.
- Others: `TObserved<T>`, `TScopeGuard`, `TStrongType`. Hot paths (step, AI, collision) use no general heap.

## Parameters
- Large types (strings, containers, `TFunction`, structs over 16 bytes) by `const T&` (or `T&`/`Out`); simple values by value, `const` in the definition only.
- C++20 (`/std:c++20`; CMake and the vcxproj both use it).

## Casts
- No `dynamic_cast`. Game objects: `ObjectCast<T>(Obj)` (tag check + `static_cast`; new classes add an `ObjectClass` specialization); the factory returns the needed type (`CreateFromConfig<Tank>`, `FindObject<Tank>`, `ForEachObject<Tank>`).
- Engine nodes: `CheckedCast<T>`; whoever creates the object records its type (`ENodeType`, `TypedScene<SceneKind::X>` + `SceneCast`, widget `FromNode`). Never guess a type.

## Comments
- Prefer none; name things well. Comment only a non-obvious "why" in one line: template-heavy code, low-level memory/bit/intrinsic code, direct external API use (flags, call order, return handling).
- No retelling, step lists or change history. Do not touch comments in code you are not editing. Every main class has a `/** */` doc comment in its header. No profanity.
