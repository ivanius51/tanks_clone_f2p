# Player bot: shot prediction and incoming shells

## Facts checked in the code
- Turn: 0.5 s per 90 degrees, 1.0 s for 180, ease-out; reversing a turn is faster (`TurnState`). Reload 0.45 s.
- Shell 520 units/s (heavy 360, mg 680, mortar 260, lobbed); player tank 150 units/s; tile 64.
- A shot asked for while turning is queued and fires when the turn ends (`Vehicle::Fire`, `OnTurnFinished`).
- Turn without driving needs no new command: a Move command, then `Stop` (it clears `bMoveAfterTurn`, the turn goes on).
- Muzzle = position + direction * `MuzzleDistance` (`Vehicle::SpawnVolley`).
- Walls on a line: `AiQueries::FindSolidFrom`. Shells can destroy each other (`bullet_clash`).
- The bot aims at the current position; `threat` is one flag from the first dangerous shell.

## Phase 1: can I hit it if I turn and shoot
1. New `Classes/model/ai/ShotSolver.{h,cpp}` (pure): input shooter position, facing, one of 4 directions, turn
   seconds, reload left, muzzle distance, shell speed, target position, velocity, half width. Output
   `{bool bHits; float Seconds; float Miss}`. fire = max(turn, reload); solve the time along the direction, then the
   sideways miss. Uses `AiTactics` style; register in `CMakeLists.txt` if sources are listed.
2. Tests in `Classes/tests/unit/headless/AiTests.cpp`: still target, crossing target (miss and hit), target behind,
   reload longer than turn, shell slower than a receding target.
3. `AiQueries`: best solution over 4 directions for one enemy, false when a solid wall is nearer than the target.
4. `PlayerBot`: inputs `hit_now`, `hit_turn` (1 - miss / half width, 0..1), `time_to_hit`, `target_crossing`;
   set in target choice and in `FireAndUse`.
5. `PlayerBot`: move action `aim`: Move towards the best direction, `Stop` on the next think, shoot.
6. Tables `player_bot_{target,move,utility}.json`: new entries at weight 0 (action `aim` with a gate on `hit_turn`).

## Phase 2: incoming shells
1. `ShotSolver::Impact`: seconds until a shell reaches the tank (or none), and seconds needed to leave its lane
   (turn + distance / speed).
2. `PlayerBot::UpdateSituation`: all enemy shells, walls counted; inputs `impact_seconds`, `can_escape`,
   `can_block`, `can_kill_first`, `shells_incoming`. Keep `threat` as is.
3. Tables: weight 0 entries in move and utility.

## Phase 3: search
`tools/tune_loop.py`: after the sweep, change several values, keep the best few sets and mix them; more seeds.

## Check after each phase
Build `tools/build.ps1 -Configuration CMakeTest`; `--test=unit --background --max-time=400`; same seeds before and
after: games won, shots per kill, hits taken. Every new weight starts at 0, so phase work changes nothing by itself.
Do not change the lab game copies while a sweep runs.

## Open
- Sim runs differ slightly between starts; find the cause before trusting small gains.
- Lobbed and ricochet shells: phase 1 treats lobbed like a straight shot and ignores bounces.
