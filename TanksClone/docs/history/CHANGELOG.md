# TanksClone changelog

Screenshots and clips of each iteration are in `docs/history/<folder>/` (rule: `.claude/rules/workflow.md`).
Dates of the earliest stages are unknown and marked "earlier".

## Earliest iterations (earlier)

Screenshots of these features from the current build: [00_earlier-features](00_earlier-features/).

- **00.1 Template refactoring.** `tanks` namespace, `constexpr` instead of macros, `unique_ptr` in the factory, cross-platform `ConfigReader`, object factory from JSON (`createFromConfig`, `move_animation`); fixed UB, `nullptr` in `CommandsManager`, keyboard command delivery.
- **00.2 Game, menu, editor.** Screens: loading, menu, game, upgrades, settings, editor. Bullets, walls, bonuses (ammo, repair), explosions, sounds. Enemy AI (`Wander`, `Hunter`), spawn points, 16x11 levels in JSON, profile saving, upgrade shop.
- **00.3 Extensible enemies.** Stats, buffs and abilities as separate entities; enemies as `configs/enemies/<Id>.json` files with Light / Medium / Heavy / Boss classes; spawners `E`, `1`-`9` with pools and limits, waves, boss on level 6.
- **00.4 MOBA-style HUD.** Level top bar, player panel (portrait, health, ammo, reload, stats, ability slots with cooldown), shield bubble.
- **00.5 Test infrastructure.** `Classes/` split into folders, dependency-free unit tests, `PlayerBot`, `--test` mode with a report and exit code. Bullet CCD and movement substeps, FPS limit in settings.

## 2026-11-19

- **01 MVP cleanup** ([folder](2026-11-19_01_mvp-cleanup/)): Cocos template leftovers removed (HelloWorld, CloseNormal, template comments, icon); own generated pixel-art instead of borrowed art; atlases from `tools/pack_atlases.py`; resource manifest (a level loads only its tileset and its enemies); field and desert tilesets; synthesized sounds; `Resources/` structure; `dist/Debug`, `dist/Release`, release archive; `.gitignore`; Release without engine physics (Box2D, bullet).
- **02 Fonts, Ukrainian, Test build** ([folder](2026-11-19_02_fonts-ukrainian-test-build/)): OFL fonts Press Start 2P and PT Sans with licenses; Ukrainian localization; third configuration Test (Release optimizations + `--test` and F3).
- **03 Machine gun and cell walls** ([folder](2026-11-19_03_machine-gun-brick-chipping/)): second weapon (machine gun, Q / Tab, no ammo use); 4x4-cell walls, a bullet chips cells from the side it hits, a gap can be shot open and driven through; menu autotests (button presses on all screens, temporary profile); "Balance and difficulty" section in the ROADMAP.
- **04 Stuck tanks, FPS, Steam planned** ([folder](2026-11-19_04_stuck-tanks-fps-fixes/)): no spawn inside a tank, overlapping tanks drive apart; FPS limit works in game (menu 60, vsync through WGL, 1 ms timer); crowd autotests and FPS measurement; "Network play (Steamworks)" section in the ROADMAP.
- **06 Display settings** ([folder](2026-11-20_06_display-settings/), 2026-11-20): windowed / borderless fullscreen, window size (Auto, 100-200 %), sharp or smoothed pixels, vsync separate from the FPS limit, effects volume; all saved in the profile and applied at once; menu autotests check the window size and applying settings. Clips are MP4 now (ffmpeg).
- **05 No grid snapping** ([folder](2026-11-19_05_no-grid-snap-corner-assist/)): turning no longer moves the tank; corner sliding (`corner_assist` in JSON); enemy AI turns near a cell center on its own; the bot no longer stands on the spawn point; `--showcase` mode (screenshots and clip) and `tools/make_gif.py`.
- **07 Window position, HD/SD** ([folder](2026-11-20_07_window-position-hd/), 2026-11-20): the window opens where it was left; HD/SD texture switch in settings; build fixed; 3 FPS tests failed only because of an unfocused window (20 FPS cap).
- **08 Seamless ground** ([folder](2026-11-20_08_seamless-ground/), 2026-11-20): field and desert ground tiles (SD and HD) are seamless: wrapped noise shared by all 4 variants, details cross the edge; `tools/check_tileable.py` checks the seams; rule in `docs/ART_GUIDE.md`; atlases repacked.
- **09 Editor panels** ([folder](2026-11-20_09_editor-panels/), 2026-11-20): editor panel split into a tabbed palette (walls, units, bonuses, tools; from `configs/editor/palette.json`) and a separate action panel (Save, Check, Clear, Back, enemy counter); layout computed by engine-free `model::EditorLayout`; unit tests and `--test` autotests.
- **10 Fonts after HD/SD** ([folder](2026-11-20_10_font-atlas-scale/), 2026-11-20): fixed garbled menu text after switching HD/SD (and always in the Test build): the font atlas cache is cleared, labels take the new atlas on `ContentScaleChangedEvent`; SD->HD->SD test.
- **11 Level 1 playtest** ([folder](2026-11-20_11_playtest-level1/), 2026-11-20): manual play of level 1 in the Test build, screenshots and notes on oddities found.
- **12 Loading screen** ([folder](2026-11-21_01_loading-screen/), 2026-11-21): resource manager work: ids instead of paths, ref-counted handles, preload sets, loader thread (`WorkQueue`), audio on `AudioEngine`; campaign levels now open through a loading screen with a progress bar and a progress log.
- **13 Ports** ([folder](2026-11-21_02_ports/), 2026-11-21): audio, storage and input behind ports (`ports/`, Cocos adapters in `platform/cocos/`); profile saved as `profile.json` with a one-time conversion of the old plist; key handling in engine-free `PlayerControls`; tests with fake ports.
- **14 Resource placeholders** ([folder](2026-11-21_03_resource-placeholders/), 2026-11-21): fixed the empty resource table on a normal launch (no sprites, no player); missing frames, fonts and sounds get placeholders and are recorded in a status book; tests for startup order and a run-wide missing-resource check.
- **15 Pause, input, text size, aspect ratios, splash** ([folder](2026-11-21_04_pause-input-aspect/), 2026-11-21): hold to fire; true pause with in-game options; Esc/Back as back; text size setting; screens fill 4:3, 16:9, 16:10 and phones with a floating HUD; startup splash window, the game window appears already placed.
- **16 Input actions, UI configs** ([folder](2026-11-21_05_input-actions-ui-configs/), 2026-11-21): keys -> actions per input context from `configs/input.json`; UI layout, colors, text sizes, HUD anchors and the splash in `configs/ui/*.json`; scene fades without the jump to the left; splash minimum time; level tests in fixed steps.
- **17 Menu volume, shield hits, upgrades scroll** ([folder](2026-11-21_06_menu-volume-shield-scroll/), 2026-11-21): Left/Right step a focused setting; volume in 5% steps; a bullet hitting a shield vanishes with a ripple; the upgrades list scrolls.
- **18 Upgrade branches** ([folder](2026-11-21_07_upgrade-branches/), 2026-11-21): per-weapon upgrade lines (unlock, reload, damage) with prerequisites; weapons open after progress on other lines; locked rows show what they need.
- **19 Upgrade tree blueprint** ([folder](2026-11-21_08_upgrade-tree/), 2026-11-21): the shop is a blueprint of the tank, top and side views; weapon tabs above the turret with a box of the picked weapon's upgrades; round nodes with level rings linked to tank parts; new move speed and max HP upgrades; arrow navigation.
- **20 Achievements, hidden upgrades** ([folder](2026-11-21_09_achievements/), 2026-11-21): counters in the profile, data-driven achievements shown on the result screen, upgrades hidden until an achievement (ammo belt after 50 kills).
- **21 Death penalty, paid repair** ([folder](2026-11-21_10_death-penalty/), 2026-11-21): each loss on a level shrinks starting health and ammo (floor 40%) until the level is won or repaired for coins from the result screen; deaths per level saved in the profile.
- **22 Difficulty modes** ([folder](2026-11-21_11_difficulty/), 2026-11-21): easy/normal/hard/nightmare from config scale enemy health, damage, spawn interval and coins; chosen in Settings, saved in the profile; the death penalty is off on easy.
- **23 Enemy drops** ([folder](2026-11-21_12_drops/), 2026-11-21): pseudo-random drop tables with pity, small repair / ammo / coin pack pickups that blink out, drop chance per difficulty.
- **24 Coin pack art** ([folder](2026-11-21_13_coin-art/), 2026-11-21): the coin pack pickup has its own gold coin sprite (SD and HD) instead of the tinted ammo icon.
- **25 Wheeled BTR** ([folder](2026-11-21_14_wheeled-btr/), 2026-11-21): new "wheels" movement that turns along an arc, fast armored car enemy with a machine gun burst, in levels 2 and 4.
- **26 Ram vehicle** ([folder](2026-11-21_15_ram/), 2026-11-21): Charge ability rams an enemy in line, contact damage, then a stun; ram enemy in levels 3 and 5.
- **27 Splitter** ([folder](2026-11-21_16_splitter/), 2026-11-21): enemies can split into smaller tanks on death (split_into / split_count); splitter enemy in level 4.
- **28 Shield bearer** ([folder](2026-11-21_17_shield-bearer/), 2026-11-21): hits are classified front / side / back; frontal_shield and rear_damage_scale config keys; shield bearer enemy in level 3.
- **29 Mortar** ([folder](2026-11-21_18_mortar/), 2026-11-21): lobbed weapons fly over walls and blast an area on landing; mortar enemy in level 5.
- **30 Engineer** ([folder](2026-11-21_19_engineer/), 2026-11-21): Repair ability heals the most hurt allies nearby on its own; engineer enemy in level 4.
- **31 Minelayer** ([folder](2026-11-21_20_minelayer/), 2026-11-21): LayMine ability drops the mine bullet behind a driving tank; minelayer enemy in level 5.
- **32 Cloaker** ([folder](2026-11-21_21_cloaker/), 2026-11-21): Cloak ability fades a tank nearly invisible and back, a hit reveals it; cloaker enemy in level 5.
- **33 Boss phases** ([folder](2026-11-21_22_boss_phases/), 2026-11-21): "phases" in tank configs (abilities, buffs, escorts at a health share); the boss enrages, lays mines and calls two escorts below half health.
- **34 Difficulty multipliers** ([folder](2026-11-21_23_difficulty_multipliers/), 2026-11-21): bullet speed, enemy reload and spawn count per difficulty; a best score for each mode.
- **35 Difficulty AI** ([folder](2026-11-21_24_difficulty_ai/), 2026-11-21): per-mode enemy ability cooldowns, AI reaction, fire rate, aim tolerance and friendly fire.
- **36 AI tactics** ([folder](2026-11-21_25_ai_tactics/), 2026-11-21): enemies lead their shots, dodge incoming bullets, flank and retreat when hurt (model::AiTactics).
- 2026-11-21 #37 AI feature switches per profile, enemy, difficulty and level; enemies guard pickups and play as a group (pin + flank)
- 2026-11-21 #38 Player base tile 'H' (losing it loses the level), enemies attack it; anti-camping hunts a player who stays put
- 2026-11-21 #39 AI cover (step out of the line of fire while reloading) and fake turns
- 2026-11-21 #40 AI debug view: F4 shows each enemy's current tactic over the tank
- 2026-11-21 #40b AI debug view also shows each enemy's HP and when it is reloading
- 2026-11-22 #40c AI debug view: over each tank only '#n tactic'; a side panel lists every enemy's hp, armor, damage, speed, phase, reload, buffs and ability cooldowns
- 2026-11-22 #41 Tank look: tactic lamp, staged cracks, hit-face holes, light/dark smoke, dirt when slowed; look gallery test level
- 2026-11-22 #42 Tank art in two layers: hull and turret (turret on top), ready for separate turret art
- 2026-11-22 #43 Hit effects per collision (effects.json, sparks per material) and a Debug menu with galleries: tank looks, hit effects, all tanks
- 2026-11-22 #44 Separate left/right track layers animated by speed (outer track only when turning); bigger hit sparks
- 2026-11-22 #45 Small effects: muzzle flash, bullet fizzle at range end, dust behind moving tanks, pickup sparkle
- 2026-11-22 #46 Side hits: stacking slow, a big side loss stops the tank with track sparks (side_hits.json, model::DamageState)
- 2026-11-22 #47 Supply crates: level bonuses sit in crates that must be shot open; C tile crate drops a random bonus
- 2026-11-22 #48 Fuel barrel (F tile): explodes when shot and hurts every tank nearby; loader accepts C and F tiles
- 2026-11-22 #49 Script player (model only): level script steps wait, move_to, face, shoot, caption, until; unit tested, not in the game yet
- 2026-11-22 #50 Bullet clash (bullet_health) and friendly_fire_share: difficulty switches, off by default
- 2026-11-22 #50 follow-up: bullet clash turned on for Easy and Normal
- 2026-11-22 #51 Scripted scene: level 1 friendly-fire demo driven by the level script (SceneScript)
- 2026-11-22 #52 Kill credit only for the player's kills; broken wall cells fly out as debris
- 2026-11-22 #53 Tank damage overlays clipped to the tank sprite outline
- 2026-11-22 #54 Tank destroy animation: burning wreck with smoke, hull pieces fly out
- 2026-11-22 #55 Tank corpse: the wreck stays as an obstacle, breaks after 2 hits, gone after 20 s
- 2026-11-22 #56 unique corpses: per-vehicle wreck art without turret, turret flies off, corpse HP from overkill
- 2026-11-22 #57 wreck gallery; switch galleries from the pause menu
- 2026-11-22 #58 upgrades weapon fan-out on turret, full-window background; enemies counter counts all defeated
- 2026-11-22 #59 machine gun overheat; turn time per quarter turn, slower turns
- 2026-11-22 #60 gamepad: XInput pads feed input.json bindings (stick, triggers)
- 2026-11-22 #61 editor fixes: fullscreen click offset, base texture, Game Over with a tank/base reason
- 2026-11-22 #62 editor objects: wreck, mine, barrel, random box in the palette and level maps
- 2026-11-22 #63 smoke: black soot at low HP, separate light wisps over wrecks
- 2026-11-22 #64 walls and dirt: every part breaks away, seamless cells, denser mud
- 2026-11-22 #65 wall rims, faster debris, muzzle flash over the barrel with a flare
- 2026-11-22 #66 soft stepped wall edges, editor barrel/crate icons, muzzle flash tuned
- 2026-11-22 #67 wall edges 50/70/90 with an overlap rim outside the block
- 2026-11-22 #68 shot glow on the hull, hit effects on the struck face, walls keep one look when hit
- 2026-11-22 #69 muzzle flash per weapon and barrel count; plain walls break without a blast
- 2026-11-22 #70 track ruts and tire marks on the ground
- 2026-11-22 #71 wreck art fix, per-checkout engine build folder, PCH, /W4 clean
- 2026-11-22 #72 gamepad in pause menu, left/right on all settings, clang-cl strict check
- 2026-11-22 #73 cloak-win-grace: full cloak, split parts not counted, 15 s bonus time after a win (Back skips)
- 2026-11-22 #74 player-kills-only: enemies killed by enemies are replaced, not counted
- 2026-11-22 #75 gamepad-hints: HUD and menu hints follow the last input device
- 2026-11-22 #76 ai-paths-size: square tank collision, smaller enemies, AI clears breakables, grid pathfinding, blocked-level check
- 2026-11-22 #77 Menu click/move sounds
- 2026-11-22 #78 WAV decoder fixes silent sound; output device option; --test=audio
- 2026-11-22 #79 Background music (calm/intense, crossfade); music volume; tools menu fixes
- 2026-11-22 #80 Synthwave music style; calm_7; four tracks restyled
- 2026-11-22 #81 Cyberpunk music with ambience, softer drums; drumless menu music; quieter music when paused
- 2026-11-22 #82 Softer drums; per-level music; arranged level_1 track
- 2026-11-22 #83 CC0 music (18 tracks), longer quieter generated music, menu fade and volume cap, credits data, tileset pilot tool
- 2026-11-22 #84 Readable music file names; texture look mockups
- 2026-11-23 #85 Wall look mockups (tool only): side mask rule, cast shadow over tanks, tilted tanks
- 2026-11-23 #86 Configs split: look/balance parts for walls and props, side_hit_sparks, tank_corpse, music_rules, upgrade_tree, buff_icons
- 2026-11-23 #87 Polish language; languages are a config list (id, own name, strings, fonts), profile stores the id, missing keys/glyphs logged
- 2026-11-23 #87 Weapons as own configs; upgrade tabs and HUD icons come from them
- 2026-11-23 #88 HUD weapon switch button: separate icon button (arrows + key hint) on the weapon slot, clickable
- 2026-11-23 #89 Widget factory step 1: JSON widget files (button, keycap, icon), engine-free row/column/anchor/stack layout that re-flows on text changes; settings list fits the screen, title no longer overlaps the first button
- 2026-11-23 #90 Widget factory step 2 (HUD): hotkeys use the keycap widget, switch bar is a widget (ring + keycap); test runs have a wall-clock cap (--max-time, 30s default)
- 2026-11-23 #91 Widget factory step 3: overlay, control hints, settings panel and main menu are widget files (centred groups that fit the screen); appended nodes, hidden children and wrapping labels
- 2026-11-23 #92 Widget factory editor parts: grid layout, grow/stretch/opacity keys, part recolouring; dock, tab, list item, context menu, tile widget files (editor itself not started)
- 2026-11-23 #93 Editor slice 2: dock layout model, docks as widget files with collapse handles, scrolling map (wheel, drag, scrollbars, minimap, virtualized cells)
- 2026-11-23 #94 Editor slice 3: tools, map right-click menu, History tab with undo/redo/jump
- 2026-11-23 #93 Widget factory step 4 (Upgrades): nodes and side panel are widget files; new pivot and radius keys; tree, links, focus and shop logic stay in code
- 2026-11-23 #94 Widget factory: HUD bars (health, ammo, reload, enemies) are widget files with the new bar part (fraction, fill color at run time)
- 2026-11-23 #95 Editor slice 4a: Library tab (Campaign/Custom/Test dev), Open/New, Save into the source tree in dev builds or as a custom copy; custom campaigns and the sequence editor still to do
- 2026-11-23 #95 Bar animation: HUD health/ammo/enemies bars ease to new values, health leaves a draining damage trail (anim_time, trail, trail_delay keys of the bar part)
- 2026-11-23 #96 Editor fixes (tiles in dock, stepper widget, campaign levels editable, dock unhide handle, menu close race) and a separate --test=editor mode that clicks through the editor UI
- 2026-11-23 #97 Custom campaigns: menu entry and play (own progress and coins), editor Campaigns tab (order, add, remove, delete), unit and editor tests
- 2026-11-23 #98 Editor Library with Main/Custom/Test groups and user campaigns, level controls group, map zoom and Fit, mirrored right-click menu fix, dock padding and clickable collapsed strip
- 2026-11-23 #99 Widget files: text fit (max_width, min_scale, max_chars), child state keys, variants, hot reload, ToConfig save with round-trip test; unit tests 237
- 2026-11-23 #100 Map scale setting (Auto default) replaces window size: MapCamera model, playfield zoom with player-following camera, auto-sized window
- 2026-11-23 #101 Widget hover (HoverBook + HoverManager, hover_* keys, layer) and data-driven animation (AnimationDef/Player, easing, cfg.anim.* files); unit tests 245
- 2026-11-23 #102 model::SplitIconMarkup ({icon:name} runs in label text, engine-free, tested); unit tests 246
- 2026-11-23 #101 model::VisibilityMap: one visibility query (fog square, camera rect, map) for all objects and animations, unit tested
- 2026-11-23 #103 model::BarMeter (bar follow with easing key anim_easing, trail) replaces bar code in LayoutWidget; editor context menu sets the modal hover layer (menu_item layer 10); unit tests 248
- 2026-11-24 #102 Script setup steps set_health, buff, tactic, end_level (model + SceneScript hooks, unit tested)
- 2026-11-24 #104 Label {icon:frame} markup (row of text and icons), pause/options dialogs make hover modal (HoverManager::PushModal), upgrades weapon links follow the flying buttons; unit tests 250
- 2026-11-24 #103 Script event waits: kills/defeated/pickups/wave >= N and player.in_area, unit tested
- 2026-11-24 #105 Widget editor (Debug menu, debug builds): preview, part selection, number steppers, undo/redo, save to source; WidgetEditSession unit tests; unit tests 254
- 2026-11-24 #104 Campaign list file levels/campaign.json (model::CampaignList) replaces probing level ids by index
- 2026-11-24 #105 Map resize: EditorDocument::Resize and undoable ResizeMapCommand (model only, no editor UI yet)
- 2026-11-24 #106 any-map-size: level size from rows, no fixed 16x11 (docs/history/2026-11-24_106_any-map-size)
- 2026-11-26 #107 editor-level-type: tileset picker in the level editor, editor dock/stepper views (docs/history/2026-11-26_107_editor-level-type)
- 2026-11-26 #108 editor-layers-tilesets: snow/dirt/city tilesets, level layers (objects, points), editor resize and points (docs/history/2026-11-26_108_editor-layers-tilesets)
- 2026-11-26 #109 json-editor-sliders: editor panels as JSON widgets, glyph/clip/tiled/slider widget features, sliders for zoom and volume (docs/history/2026-11-26_109_json-editor-sliders)
- 2026-11-27 #110 main-menu-widgets: main menu on JSON widgets, gradient button styles, rounded translucent panels, garage with real damaged tank, tank state script (docs/history/2026-11-27_110_main-menu-widgets)
- 2026-11-27 #111 tank-tilt: tilted tank look (squash, side wall, raised turret with shadow) from sprite-relative settings, coin crop fix (docs/history/2026-11-27_111_tank-tilt)
- **112 Floors per season** ([folder](2026-12-07_112_floor-seasons/), 2026-12-07): painted forest, water, mud and road for every tileset in all graphics presets and the pixel art style; two-layer forest, blended floor edges, wall drifts, plain city ground.
- **113 Replay and tank motion** ([folder](2026-12-07_113_replay-and-motion/), 2026-12-07): record and play back a level (--record / --replay); recoil, start/stop lean and camera shake.
- **114 Slow motion upgrade, trails and light shadows** ([folder](2026-12-08_114_slowmo-upgrade-trails-lights/), 2026-12-08): slow motion is a buff and a 100-coin upgrade; bullet trails; flashes and bullets cast shadows from walls and tanks.
- **115 Long shadows and shockwave** ([folder](2026-12-08_115_long-shadows-shockwave/), 2026-12-08): shadows stretch at a low sun and swing from explosions; blast ripple; canopy shadows; stronger ground relief; boxed tilt for crates and base.
- **116 Wall faces and tank shadow** ([folder](2026-12-08_116_wall-faces-tank-shadow/), 2026-12-08): walls have real side faces; tank shadow attached under the tank, turret shadow on the hull; sprite shadow length setting.
- **117 Concrete walls and turret side** ([folder](2026-12-08_117_concrete-turret-side/), 2026-12-08): stone walls are reinforced concrete with a rusted rebar mesh; the turret has a side face.
- **118 Height shadow pass** ([folder](2026-12-08_118_height-shadow-pass/), 2026-12-08): optional single shadow rule from wall and caster heights, so walls shade tanks.
- **119 Sprite and CPU wall sides** ([folder](2026-12-08_119_sprite-wall-sides/), 2026-12-08): separate front faces in the CPU baker and in sprite walls, including the pixel art style.
- **120 Wall corners and palisade** ([folder](2026-12-08_120_wall-corners-palisade/), 2026-12-08): brick joints meet at the top edge; wood walls are a log palisade; pixel art flat again.
- **121 Log pile and cap bricks** ([folder](2026-12-08_121_logpile-capbricks/), 2026-12-08): wood walls are a tied log pile; brick walls have a cross-laid cap and foreshortened front courses.
- 2026-12-08 122 wall_projection: true tilted view for walls (39 deg), rise and hiding in 3D look, Classic inside the tile, Pixel art flat
- 2026-12-08 123 style_split: ArtStyle, WallProjection and MergeMaterialPainter split out, GPU layers share one helper; same picture
- 2026-12-08 124 brick_rows: one-tile wall tops show 2.5 brick rows; brick_top_rows in tile_merge.json and a slider in the F5 panel
- 2026-12-08 125 game_scene_split: scenery, enemies and loot, pause, result, ghosts, AI overlay and tuning panels moved to scenes/battle
- 2026-12-08 126 brick_rows_275: smaller bricks on wall tops, brick_top_rows 2.75
- 2026-12-08 127 brick_even_rows: wall tops have equal brick rows, no short strip where tiles meet
- 2026-12-08 128 editor_scene_split: levels and drafts, map drawing, library tab and context menu moved to scenes/editor
- 2026-12-08 129 particles_weather: weather per tileset (views/weather.json), debris, dust, sparks and scorch marks on hits, wall breaks and blasts by source
- 2026-12-08 130 view_factory: game/fx moved to view/cocos/fx; ObjectsFactory makes views through ports::IViewFactory (CocosViewFactory)
- 2026-12-08 131 game_off_cocos: game/ names no Cocos types or view code; objects work with IsInWorld, the visual port draws tank look and walls, Vehicle makes the wreck
- 2026-12-08 132 wreck_expiry: tank wrecks nobody breaks blow up after 20 s (the lifetime timer never started before)
- 2026-12-08 133 wreck_warning: a wreck heats red and smokes for its last 4 s before it blows up
- 2026-12-08 134 upgrade_layout_editor: F2 on the upgrades screen drags tree nodes and branch starts and saves menu.json; widget editor opens the blueprint; hit gallery shows the new blasts, breaks and wreck smoke
- 2026-12-08 135 effects_editor: debug effects editor with sliders and save; the upgrade tree is dragged from the widget editor, where a click works as in the shop
- 2026-12-08 136 upgrade_icons: the tree editor changes an upgrade's icon; slow motion shows the flash; showcase parts widget-views and widget-loop
- 2026-12-08 137 widget_editor_crash: a rebuild removed the selection frame after its parent had destroyed it; showcase part widget-select repeats the clicks; menu views are named in the list
- 2026-12-08 138 widget_editor_view: settings menus show their tabs; zoom out, wheel zoom and fit; anchors offered only where they act; a view for the settings description panel
- 2026-12-08 139 editor_save_preview: editor saves keep the hand-written layout and also update the running copy; the view list draws previews; a nested widget opens on its own
- 2026-12-08 140 config_pack: Release reads its configs from a binary zlib pack (configs.pak); localization stays JSON; fixed the campaign list never being read
- 2026-12-08 141 media_pack: the Release copy gets WebP textures (lossless for normal maps and pixel art) and Vorbis q1 music; Resources keeps the originals
- 2026-12-08 142 reference_assets: art sources and their scripts moved out of TanksClone; fixed art.ps1 running nothing for a single action
- 2026-12-08 143 cleanup_docs_previews: old run logs, traces and dumps are removed by build and verify; history pictures are WebP; settings previews retaken without debug drawing
- 2026-12-08 144 ultra_walls: ultra drew every wall pattern at half size (pattern_scale 2); it now has the same layout as high at double resolution
- 2026-12-08 145 core_off_cocos: core/ and game/ name no engine types; shipped files are read through ports::IFileSource; verify.ps1 fails if an engine-free layer names the engine
146. 2026-12-08: Ultra uses the single shadow pass (wall and caster heights), so walls shade tanks. The pass now draws with the main traversal transforms; on a wide window it had moved walls and tanks aside.
147. 2026-12-08: Most of services/ is off the engine (input, level legend, profile, UI style, music, dev saves, glyph check); hover tracking moved to ui/, sprite lighting to view/. The engine guard now covers services/ except atlas loading, resource loading and display settings.
148. 2026-12-09: The crowd benchmark takes --quality=<0-3> and --art-style=<0-2> to compare frame times.
149. 2026-12-09: Window, vsync and texture-set settings reach the screen through a display port (IDisplay); the window code moved from services/ to platform/. Only atlas and resource loading are left on the engine in services/.
150. 2026-12-09: Settings get separate Screen and Graphics tabs. A worn brick wall with a few cells left crumbles when a shot lands close; cells falling off give dust and chips (break_brick_part), and the big break_brick plays only when a whole tile goes at once. The effects editor keeps its sliders and numbers steady, and an effect frame the art does not have ends the animation instead of showing the missing-picture texture.
151. 2026-12-11: Big decor shadows are built from the current sun and follow it (turned, low sun, camera pitch); plants, stones, planks and lying things sit in a shallow pit; a flower head stays on its stalk. The splat ground is drawn by a fragment shader, the processor picture stays as the fallback ([folder](2026-12-11_151_decor_shadows_splat_gpu/)).
