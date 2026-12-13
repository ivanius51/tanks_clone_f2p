# Level editor and level data plan

Agreed with the user on 2026-11-23; compacted 2026-12-11 (finished steps are short, the full text is in git history). Level keys and legend: `docs/LEVEL_FORMAT.md`.

Scope rule: editing original (campaign) levels, test levels and showcase exists in Debug and Test builds only. Custom levels and custom campaigns work in every build (`ports/IStorage`).

## Design decisions
1. Config first, editor later: every feature is expressible in JSON and unit-tested; the editor edits that data and need not expose every field.
2. Test and showcase cases become scripts (set health, hits from a side, buff, tactic, effect at a point). Galleries (`configs/test/galleries/`) stay JSON. Animations are JSON only.
3. The Model simulates everything. Visibility (camera + fog) is decided in the ViewModel; the View draws its list. Fog never changes the simulation.
4. Fog of war is per level: `fog_of_war { enabled, vision_tiles, show_initial_walls }`, a square (Chebyshev) vision; outside it only the initial static map is drawn.
5. Large maps show as many columns as the window ratio allows and render only visible cells plus a margin. Small one-screen maps on wide windows get plain filler ground (user decision), never letterbox bars.
6. Level size comes from `rows` (any width and height); the level generator must write the same format.

## Steps
1. ✅ **Lossless level model:** `model::LevelJsonWriter`, unknown keys kept in `LevelData::Extra`, `fog_of_war` read and written, a unit test keeps shipped levels equal to the writer's output.
2. ✅ **Library and saving (model):** `model::CustomLibrary` (custom levels and campaigns, `custom_library.json`), `configs/levels/campaign.json` as the campaign order. The Library panel, dev save into `Resources/` and the custom-campaign menu follow the status line of the editor UI below; check the code before relying on them.
3. ✅ **Layers, points, size:** any map size, `objects` and `points` layers (read, written, round-trip tested), Width/Height steppers (undoable `ResizeMapCommand`), Ground/Points layer stepper.
4. ⬜ **Fog of war drawing:** `fog_of_war` is read and kept; nothing draws it. ViewModel builds the draw list from the camera rect and the vision square; test: no entity outside the square is listed, the bot still wins fogged levels; editor gets a "Fog of war" checkbox and `vision_tiles` field.
5. 🔧 **Script steps (config only):** done: `wait`, `move_to`/`move_by`, `face`, `line_up`, `shoot`, `caption`, `until`, `set_health`, `buff`, `tactic`, `end_level`, `lock_input`/`unlock_input`, camera steps, `command`. Open: `spawn`, `hit` (side, count), `play_effect`, `give_pickup`, `play_sound`, `set_difficulty`, `set_ai_features`, waits on events (`kills >= N`, `pickup.taken`, `player.in_area`, `actor.destroyed`). Tests mirror the `ScriptPlayer` tests.
6. ⬜ **Inspector and script list:** generic data-declared fields (number, toggle, dropdown, text) for level meta, enemy pools and waves; script step list (add, remove, reorder, edit); "run on selected point" preview through `GameScene::CreateForTest`.
7. ⬜ **Showcase and test cases as data:** `showcase.json` (level, time, wave trim, script) run by `tests/Showcase.cpp`; test levels written as scripts from step 5.

## Editor UI (decided 2026-11-23, 16:9)
- Layout: left dock tabs Library + Level, bottom dock Palette, right dock tabs History + Script; the map is a pan/scroll view (scrollbars, wheel, drag, minimap); each dock has its own collapse handle. Panels are JSON (`configs/ui/widgets/editor_*.json`), `EditorScene` binds data by widget id.
- No toolbar: tools (Select, Place, Eraser, Move) and Undo/Redo are in the map's right-click menu; right-clicking an object adds Go to category, Remove, Move (pick up, then click the target cell). Select jumps the Palette to the object's category.
- Undo/Redo: `EditorCommand` (Apply, Revert) with `EditorHistory` (a new command clears redo); commands Add, Remove, Move (one undo step). Script edits are whole-script snapshots, one history entry each ("Script changed"). History tab: Undo, Redo, click an entry to jump.
- Palette: `configs/editor/palette.json` (tabs, entries) plus the legend entry's picture and scale; layout and colours: `configs/ui/editor.json` via `viewmodel/EditorStyle`.

## Risks
- Writing into `Resources/` must be impossible in Release (build-config gated); fog culling stays in the ViewModel; the inspector needs a small reusable widget set (lists, fields) first.
