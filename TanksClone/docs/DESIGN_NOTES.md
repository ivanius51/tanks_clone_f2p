# Design notes

Dated decisions that still hold. Read when working on the named area. Plans and status live in `ROADMAP.md`; finished work in `docs/history/`.

## Resources, configs, data
- (2026-11-20) No raw resource paths in code: resources are referenced by id (`model::ResourceId`); paths live in `configs/resources/*.json` (overridable per platform/mod). `ResourceManager` shares atlases through ref-counted handles. Level preload runs in `LoadingScene` on the `model::WorkQueue`, drained once per frame; binary configs will use the same queue.
- (2026-11-23) Configs are reached only by registry id (`cfg.*` in `configs/resources/configs.json`, constants in `core/ResourceIds.h`); no `"configs/` literal in `Classes/` (checked by `tools/clang_check.py`). Key map: `docs/CONFIGS.md`.
- (2026-11-23, 12-09) Configs split by concern: `look`/`balance`/`extends` parts are merged by `ConfigReader` into every loaded config (tanks, projectiles, weapons, pickups, walls); folders `ai/`, `progression/`, `editor/`, `looks/`, `test/`. Side hits are the `side_hit_slow`/`side_hit_stop` debuffs.
- (2026-11-23) Level legend is data: `configs/levels/legend.json` -> `model::LevelLegend`; a new map object is a legend entry (+ palette entry), no code. Languages are data too (`configs/strings/languages.json`; new language = 3 config edits).
- (2026-11-23) Level saving is lossless (`LevelDataLoader::WriteLevel`, `LevelData::Extra` keeps unknown keys); a unit test keeps shipped level files equal to the writer's output, so regenerate them after changing the writer. Format: `docs/LEVEL_FORMAT.md`.
- Only self-made art ships; `reference_assets` is reference only (`docs/ART_GUIDE.md`).

## Local profiles and co-op
- (2026-12-13) Profile window (`scenes/menu/ProfileWindow`): guest card and garage card. Names are cleaned by `ProfileManager::CleanName` (16 characters, no Cyrillic, braces or invisible characters). Turret and hull are picked from `turret_colors` / `hull_colors` in `tank_look.json`; a fixed list also keeps `SpriteLight`'s recolor cache bounded, which free RGB sliders would not. Typing is keyboard only; a new guest is made only when no free untouched one exists.
- (2026-12-13) `profiles.json` holds the players, `settings.json` the machine; `profile.json` is imported once. Each seat's tank has its own upgrades, damage and colours (`model::SeatLoadout`), recorded in the replay (format 3); playback never reads local profiles. Replays of format 2 made with a damaged tank may drift.
- (2026-12-13) Each profile has its own wallet and pays its own upgrades and repairs. A guest keeps what their seat earned and shares the win bonus if still seated at the end; the owner gets the rest (`model::RunPayout`). Achievements count the team total. Guest repair is on the main menu seat card only. Any device may edit any profile on the Upgrades screen.
- (2026-12-13) Every seated profile keeps the team score as its best.
- (2026-12-13) A tank whose player left earns no coins (`DamageSource::bAbandoned`); score and team kill counts still grow. `DamageSource::Seat` says who dealt a hit (-1: nobody seated). Replay format 4 adds seat score and kills to the state checks, not coins: only real levels pay them.

## UI and engine quirks
- Never switch scenes inside a scene's `onEnter` while it fades in (the next scene stays half entered: crash in `Bonus::Update`); start work in `onEnterTransitionDidFinish`.
- Screens fit any aspect ratio: the design resolution is the visible area (`ui/ScreenFit`, EXACT_FIT). Use `GetScreenLayout()`, never `getDesignResolutionSize()` or `getVisibleOrigin()`. `TypedScene::onEnterTransitionDidFinish` re-centres (derived scenes call `TypedScene::`).
- Startup is a native GDI `SplashWindow` with the GL window hidden until `ApplyWindowMode`. Do not change the GL window to a popup style (cocos re-applies its size on WM_SIZE; the window grows); a frame that changes exactly 2x triggers cocos' Retina branch.
- Pause: `KeyboardController::SetGameplayInputEnabled(false)`; the Director scheduler stops, so UI refreshes in place instead of `scheduleOnce`. `KEY_BACK` is an alias of `KEY_ESCAPE`.
- Text size (Small/Medium/Large) scales every `CreateLabel` via `widgets::GetUiScale()` (`configs/display.json` "text_scales").
- UI rule: positions, alignment and sizes come from the widget factory (`configs/ui/widgets/`, `cfg.widget.<name>`, `model::widget_layout`); layout re-flows when text or font size changes. Never name a class `UiWidget` (clashes with cocos `ui/UIWidget.h`). Never `sed -i` over `proj.win32`.
- Small one-screen maps on wide windows get plain filler ground, never letterbox bars.
- UI direction: no base HP display; player HP and numbers move to bars and visual damage on the art (numbers only on easy and in debug).

## Look decisions
- (2026-11-23) Wall look (mockups: `reference_assets/tools/tileset/mockup.py`): half-tile side via one row mask, applied only when no wall below; sun rims top/left; cast shadow down-right drawn over tanks, under walls; projectiles on the top layer, never shadowed. Metal = 2x2 plates, wood = 4 planks with iron straps. Built since then (walls, live decor shadows, pits, scorch craters; see `docs/history/`).

## Editor
- Plan and decisions: `docs/EDITOR_PLAN.md` (16:9, left dock Library+Level, bottom Palette, right History+Script; tools in the map right-click menu; undo/redo by commands, script edits as whole snapshots). Editing originals/test/showcase is Debug/Test only. Custom levels and campaigns: `model::CustomLibrary`.

## Working agreements
- Order set by the user (2026-11-21): new enemies -> difficulty and AI rework -> playtest, fixes and art. Keep the plan file updated after each finished item.
- Each finished iteration: 1-3 screenshots + short `notes.txt` in `docs/history/<date>_<NN>_<slug>/` (details: `workflow.md`). Replies short; do not explain how to launch the game.
- Level-logic work (model, scripts, fog) avoids editor and UI files while other threads edit them.

## Input stack for multiplayer (research, 2026-12-11)

Scope: the multiplayer-prep plan's phase 2 (local co-op, up to 4 players; "Multiple players (local co-op)" in `ROADMAP.md`) needs per-device input, and its phase 3 (online lockstep; "Network multiplayer" in `ROADMAP.md`) reuses the same command layer. Research only, nothing implemented. Facts about the repo were read from code. **Every external fact below is *unverified* until a spike builds it**: the Cocos 3.17.2 controller internals (GLFW joystick, mapping table, `getDeviceId()` reuse, Android forwarding), SDL API names and behaviour, size and licence figures, and how Steam Input and GameInput behave.

### Today
- `ports::IInputSource` has one method, `SetButtonHandler`; it emits `model::ButtonEvent{InputButton{Device, Code, Player}, bPressed}`. `Player` is already a field of `InputButton` (pad player 1-4), but there is no device id and no connect/disconnect event.
- `CocosKeyboardInput` = Cocos keyboard listener + `win32::XInputGamepad` polled each frame (Windows only, max 4 XInput slots, slot index = player). No pads on Linux/Android.
- `InputManager` has ONE source (`GameContext::SetInputSource` + `AttachSource`), one binding set, one context stack, `IsHeld` without a player. `PlayerInputController` sends commands under the fixed name `SPlayerName = "PLAYER"` (`core/GameConstants.h`).

### Options compared
| Option | Win | Linux | Android | Hot-plug | Stable id | Verdict |
|---|---|---|---|---|---|---|
| XInput (current) | yes | no | no | poll `ERROR_SUCCESS` per slot | slot 0-3 only | keep as Windows-only adapter or drop once the fallback is in |
| Cocos `EventListenerController` (3.17.2) | yes (GLFW joystick, hard-coded name->mapping table, many pads fall to a generic layout) | yes (same GLFW path) | yes (Java activity forwards `InputDevice` events) | `onConnected/onDisconnected` events | `Controller::getDeviceId()` = GLFW index / Android InputDevice id: reused, not stable across replug | works everywhere with zero new deps, weak mapping + weak ids |
| SDL2 `SDL_GameController` (init `SDL_INIT_GAMECONTROLLER` only, no video) | yes | yes | yes, but needs SDL's JNI glue (`SDL_Android_Init`/`SDLActivity` pieces) *unverified* | `SDL_CONTROLLERDEVICEADDED/REMOVED` | instance id (per connection) + `SDL_JoystickGetGUID` (per model) + `SDL_GameControllerGetPlayerIndex`; gamecontrollerdb gives uniform mapping | best data quality, one extra dependency |
| Microsoft GameInput | Win10/11 only, GDK | no | no | callbacks | device ids | Windows overlay only, never the fallback |
| Steam Input | Steam builds on Win/Linux | via Steam | no | `ISteamInput` connect | `InputHandle_t` | optional overlay only (needs steamworks SDK, action-set model) |

### SDL and the Cocos GL view
Cocos desktop owns the window through GLFW. SDL does not have to create a window: initialising only the joystick/gamecontroller subsystems (plus `SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS`) does not touch GLFW's context (verified on Windows by the spike below, with a virtual pad), so coexisting on Windows/Linux is expected to work; pump with `SDL_GameControllerUpdate`/`SDL_PollEvent` from a scheduled per-frame callback on the main thread. Never init `SDL_INIT_VIDEO` or `SDL_INIT_EVENTS`-driven windowing (two window systems, two message pumps). Android is the risk: SDL joystick needs its Java side (`HIDDeviceManager`/`SDLControllerManager`) and JNI registration inside Cocos2dxActivity; doable but must be proven in a spike. *Unverified: I did not build this.*

### Recommendation
1. Add a second port, not a bigger `IInputSource`: `ports::IGamepadHub` (adapter-side registry), and keep `IInputSource` as the button stream. Fallback adapter = **SDL2 gamepad subsystem on Windows, Linux and Android** (`SdlGamepadHub`), because it is the only option with uniform mapping, hot-plug events and a GUID for stable ids on all three.
2. If the Android SDL spike fails, the documented Android adapter is `CocosControllerHub` (`EventListenerController`) behind the same port; the game code does not change. Cost: two adapters instead of one, which is still behind one interface.
3. Windows XInput (`XInputGamepad`) stays only as a no-dependency Windows fallback while SDL is not linked; remove it once SDL ships.
4. Steam Input and GameInput are optional overlays: compile-time flags (`TANKS_STEAM_INPUT`, `TANKS_GAMEINPUT`), extra `IGamepadHub` implementations that are registered ahead of SDL when present; Linux/Android builds never include them.

### SDL spike result (2026-12-11, `tools/spikes/sdl_pad_spike.cpp`, throwaway)
SDL 2.32.10 with only `SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER` next to a live GLFW window (the cocos GLFW 3 import lib), a virtual pad (`SDL_JoystickAttachVirtualEx`) standing in for hardware: `SDL_WasInit(SDL_INIT_VIDEO)` stays 0, GLFW keeps running, `SDL_CONTROLLERDEVICEADDED/REMOVED`, button and axis events arrive from one `SDL_PollEvent` loop, the GUID string and player index are readable, and on removal SDL itself sends button-up/axis-zero first. Real hardware (same day): the paired 8BitDo Ultimate 2C was reported by SDL (GUID `0300f57bc82d...`, name in parentheses) and by the game itself through `SdlGamepadHub` (registry id 3, buttons arrive as pad 1); Windows also lists an "Xbox 360 Controller for Windows" and Steam/Nefarius virtual-gamepad drivers, so duplicates are real. Not covered: a second pad at once, the Pro Controller, Android. The game is a 32-bit build, so the x86 SDL import library is the right one (`third_party/SDL2`, option `TANKS_SDL_INPUT`, Windows only; Linux/Android keep XInput-free builds until their SDL is set up); `SDL_MAIN_HANDLED` avoids `SDL2main`.

### Adapter per device (sketch, revised: several backends at once)
Hubs from different backends (SDL, XInput, Cocos controller, Steam Input, GameInput) run at the same time, so a hub cannot hand out `DeviceId`s: native ids collide (XInput slot 1 vs SDL instance 1) and one physical pad can be seen twice (a Steam-virtualised pad shows up as XInput and SDL). A model-side `DeviceRegistry` owns the ids.
```cpp
namespace game::ports {
struct DeviceKey {                           // what a backend knows
	FPersistentString Backend;               // "sdl", "xinput", "cocos", "steam", "gameinput"
	long long Native = 0;                    // SDL instance id, XInput slot, controller id, ...
};
enum class DeviceKind { KeyboardWasd, KeyboardArrows, Gamepad };

struct HubDevice {                           // reported by a hub, no game id yet
	DeviceKey Key;
	DeviceKind Kind;
	FPersistentString Name;
	FPersistentString Identity;              // stable hint (SDL GUID + serial, Steam id), empty if the backend has none
	bool bVirtual = false;                   // an OS/Steam emulated pad
	int VendorId = 0, ProductId = 0;
};

class IGamepadHub {                          // SdlGamepadHub, CocosControllerHub, XInputHub, SteamInputHub...
public:
	struct Event { HubDevice Device; bool bConnected; };
	struct Button { DeviceKey Key; model::PadButton Code; bool bPressed; };
	virtual ~IGamepadHub() = default;
	virtual void SetDeviceHandler(const TFunction<void(const Event&)>&) = 0;
	virtual void SetButtonHandler(const TFunction<void(const Button&)>&) = 0;
	virtual void Pump() = 0;                 // polled once per frame from the main thread
};
}
namespace game::model {
using DeviceId = int;                        // session-unique, never reused until restart; 1 = WASD keyboard, 2 = arrows
class DeviceRegistry {                       // pure C++, unit-tested with fake hubs
public:
	DeviceId Connect(const ports::HubDevice&, int InBackendPriority);   // new id, or parks the device behind a duplicate
	void Disconnect(const ports::DeviceKey&);                          // promotes a parked duplicate if the winner leaves
	DeviceId Resolve(const ports::DeviceKey&) const;                   // 0 if parked or unknown
};
}
```
- **Dedupe rule:** two hub devices are the same pad when `Identity` is equal, or when both have the same vendor/product and one is `bVirtual` and they connected within the same frame batch. The higher-priority backend stays active (steam > gameinput > sdl > cocos > xinput); the other is parked, not dropped, and takes over if the active one disconnects. Settings can switch a backend off (`ignore_backends`) when the heuristic guesses wrong. Not verified on hardware: how SDL reports a Steam-virtualised pad.
- **Slot memory:** `PlayerSlotMap` keys a reservation by `Identity` when it exists, otherwise by `Backend + Native`.
- **Hubs stay dumb:** the registry turns `DeviceKey` into `DeviceId`; `model::InputButton` gets `DeviceId Device = 0` (replacing the meaning of `Player` for pads). Keyboards are two fixed virtual devices (ids 1 = WASD+Space, 2 = arrows+Enter) produced by `CocosKeyboardInput`, which splits one physical keyboard by key set. Adapter keys: SDL instance id, Cocos controller id, XInput slot.

### Per-device routing to player slots (sketch)
- New model type `PlayerSlotMap` (pure C++, in `model/input/`): `Assign(DeviceId) -> slot 0..3`, `Release(DeviceId)`, `SlotOf(DeviceId)`; join rule: a device claims the first free slot on its first "start/fire" press in the lobby; disconnect marks the slot *suspended* (tank idles, game pauses in co-op) and keeps the Guid reservation.
- `InputManager`: one binding set per device KIND (data-driven in `configs/input/input.json`: `keyboard_wasd`, `keyboard_arrows`, `gamepad`), `Dispatch` resolves `ButtonEvent -> (slot, InputEvent)`; `InputEvent` and `IsHeld(action, slot)` gain a `Slot`; `AttachSource` accepts several sources (list instead of one pointer; `GameContext::SetInputSource` stays for tests/replay injection and overrides all).
- `PlayerInputController` is instantiated once per slot and sends commands under a new function `PlayerNameFor(slot)` (not `PlayerName`, which is the existing constant in `GameConstants.h`) ("PLAYER", "PLAYER2"..) instead of the constant; slot 0 keeps "PLAYER", which is expected to keep existing replays and level markers valid (not checked against the replay format). Replay/lockstep records `(tick, slot, command)`, never device ids, so Phase 3 does not depend on local hardware.
- UI menus keep reading slot 0 plus any-device "confirm"; the last-device hint (`GetLastDevice`) becomes per slot.

### Trade-offs / risks
- SDL adds a third-party lib to all three builds (size ~1-2 MB, license zlib: *unverified*) and an Android JNI spike; Cocos controller needs no dependency but its Linux/Windows mapping table is outdated and ids are reused.
- Two-keyboard-players share one physical keyboard: ghosting is hardware-limited, so recommend gamepads for 3-4 players.
- Steam Input remaps pads into XInput-like virtual pads (*unverified*), so SDL still sees them when Steam is running; the overlay is only needed for Steam's own configurator/glyphs.

### Next steps
1. Done: Windows spike (above). Still open: SDL linked into the real x64 game exe, a real pad, Android JNI.
2. Implement `DeviceRegistry`, `PlayerSlotMap` and per-slot `InputManager` with a fake hub in unit tests (`--test=unit`), no hardware needed.
3. Only then write `SdlGamepadHub` / fallback `CocosControllerHub`.
