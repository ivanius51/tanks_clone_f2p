# Design notes

Dated decisions that still hold. Read when working on the named area. Plans and status live in `ROADMAP.md`; finished work in `docs/history/`.

## Resources, configs, data
- (2026-11-20) No raw resource paths in code: resources are referenced by id (`model::ResourceId`); paths live in `configs/resources/*.json` (overridable per platform/mod). `ResourceManager` shares atlases through ref-counted handles. Level preload runs in `LoadingScene` on the `model::WorkQueue`, drained once per frame; binary configs will use the same queue.
- (2026-11-23) Configs are reached only by registry id (`cfg.*` in `configs/resources/configs.json`, constants in `core/ResourceIds.h`); no `"configs/` literal in `Classes/` (checked by `tools/clang_check.py`). Key map: `docs/CONFIGS.md`.
- (2026-11-23, 12-09) Configs split by concern: `look`/`balance`/`extends` parts are merged by `ConfigReader` into every loaded config (tanks, projectiles, weapons, pickups, walls); folders `ai/`, `progression/`, `editor/`, `looks/`, `test/`. Side hits are the `side_hit_slow`/`side_hit_stop` debuffs.
- (2026-11-23) Level legend is data: `configs/level_legend.json` -> `model::LevelLegend`; a new map object is a legend entry (+ palette entry), no code. Languages are data too (`configs/strings/languages.json`; new language = 3 config edits).
- (2026-11-23) Level saving is lossless (`LevelDataLoader::WriteLevel`, `LevelData::Extra` keeps unknown keys); a unit test keeps shipped level files equal to the writer's output, so regenerate them after changing the writer. Format: `docs/LEVEL_FORMAT.md`.
- Only self-made art ships; `reference_assets` is reference only (`docs/ART_GUIDE.md`).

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
