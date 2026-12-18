# Architecture

**Trigger:** Read before adding/moving classes, managers, or ports, or touching Model/View boundaries.  
**Migration Plan:** `ROADMAP.md` ("Engine-independent core").

## Principles
- **OOP:** Single responsibility per class, small functions, private fields, composition over deep inheritance, explicit dependency injection. No god classes.
- **Data-Driven:** Behavior and numbers live in JSON (`Resources/configs/`); a new entity is a new file. No magic numbers—use a named `constexpr` only when it cannot be data.
- **Memory & Types:** No hidden heap allocations in per-frame paths. Containers take the arena of their lifetime (`Frame`, `Level`, `Session`). Use `FPersistentString / FTransientString` for IDs/names (not `std::string`) and `TFunction` in Model (no `std::function`).

## Layers (`View -> ViewModel -> Model`)
- **Distinct class names per layer:** Model uses plain domain names (`GameObject`, `TankComponents`), ViewModel uses `*State` for per-object display state (`GameObjectState`) and role suffixes for the rest (`MenuDef`, `HudLayout`), View uses `*View` (`VehicleView`, `WallView`). Never give two layers the same class name.
- **Composition across layers:** `*View` owns/wraps `cocos2d::Node` and holds a handle or reference to its Model/ViewModel; never inherit a View class from a Model class.
- **Model (`game::model`):** Entities, stats, buffs, abilities, AI, spawners, waves, rules, fixed-step simulation, seeded RNG, serialization. Pure C++—no `cocos2d` types. Uses `model::Vec2f`, `RectF`, `Color` (`model/base/MathTypes.h`); engine conversions live only in View (`ui/CocosConvert.h`).
- **ViewModel (`game::viewmodel`):** Display state (HUD values, lists, progress) and events.
- **View (`game::view::cocos`):** Render adapter and input; displays ViewModel and passes commands up.
- **Ports (`game::ports`):** Interfaces (`IAudioOutput`, `IStorage`, `IInputSource`, config source, clock; Cocos adapters in `platform/cocos/`). New code accesses audio, saves, and keys only via ports—never `AudioEngine`, `FileUtils::getWritablePath`, or Cocos keyboard listeners.

## Managers
- Live in `GameContext` (`core/GameContext.h`), created in `GameManagers` typelist order (a manager may only depend on earlier ones) and destroyed in reverse.
- Register new managers in `GameManagers`; never add `GetInstance()`.
- `GameContext::Get<T>()` is the sole global access point (for View and legacy code only). Model receives dependencies via constructors, never `Get()`.
- Lifecycle: `main` owns `GameContext`; `AppDelegate` calls `Initialize()` at launch and `Shutdown()` on `Director::EVENT_RESET` while the engine is still alive.
