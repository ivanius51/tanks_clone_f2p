# Tuning the AI tables (instructions for a tuning session)

Goal: make the player bot win more campaign levels, faster, by editing the **decision tables** (JSON), one level at a time.
The tuner is honest: it changes weights, biases, curves and gates in the tables, nothing else.

## What you may change
Only files in `Resources/configs/balance/ai/` whose name starts with `player_bot_` (the bot's tables):

| File | Decides |
|---|---|
| `player_bot_move.json` | how to move: path, random, align, straight, hold, retreat, idle |
| `player_bot_utility.json` | when to fire: shoot_wall, shoot_enemy, wait |
| `player_bot_target.json` | which enemy to go for (scored per enemy) |
| `player_bot_escape.json` | when to break out (random move) or give up an enemy (switch_target) |
| `player_bot_ability.json`, `player_bot_weapon.json` | skills and weapon switch |

A table is `actions[]`; each action has `bias` and `considerations[]` (`input`, `curve` linear/inverse/square/step, `min`, `max`, `weight`, `gate`).
Score = bias + sum(weight * curve((input-min)/(max-min))). A `gate` consideration removes the action when its curve gives 0. The best allowed action wins; the action chosen last time gets a small stickiness bonus.
Exact rules: the input is normalized `n = clamp((input - min) / (max - min), 0, 1)` (min default 0, max default 1; `max == min` gives 0). Curves: `linear` n, `inverse` 1-n, `square` n*n, `step` 1 if n > 0 else 0, `logistic` 1/(1+e^(-slope*(n-mid))) (a smooth step; `mid` 0..1 default 0.5, `slope` default 10). Any curve value is then raised to `exponent` (default 1). A gate passes when its curve value is above 0 (so `blocked` with `inverse` passes only while blocked is 0; `step` with default min 0/max 1 passes when the input is above 0). Inputs beyond `max` simply count as 1. Ties: the action listed first wins. Stickiness: the action chosen last time gets a bonus, by default +0.15 in the move table and +0.2 in the fire table; a table may set its own `stickiness` (0-1) at the top level. An action may set `"combine": "multiply"`: then its score is bias times, per consideration, `1 - weight * (1 - curve value)` clamped to 0..1 (weight 1 = that input can veto the action fully). `min`, `max` and gate thresholds are free to change (the 0-5 / 0-3 limits are for `weight` and `bias`).
`hold` has bias 2 on purpose: when it is allowed (lined up, in range, facing the enemy) the bot stands and shoots.

`Resources/configs/balance/ai/utility_catalog.json` lists every action id and input name the game knows (with a description). Use only those names: an unknown action is never used, an unknown input always reads 0. You may not add new inputs or actions (that needs code: ask).

## Honest rules (no cheating)
- Do not edit C++ code, level files, enemy tables (`tank_ai.json`, `enemy_*.json`), tank/weapon/bullet stats, the test runner, time limits, seeds or `player_bot.json` settings.
- Do not make the bot invulnerable, faster, or give it more ammo or health. Do not detect the test and behave differently. A tuned table must also play well in the normal game.
- Every change must have a reason in a trace (below); no random search without reading what happened.
- Keep numbers plain: weights 0 to 5, biases 0 to 3, one decimal.

## Which files you may touch
The `player_bot_*.json` tables, and `docs/AI_TUNING_LOG.md` (create it if missing; it is your only other file). Nothing else.

## The trace
Every line of `bot_*.jsonl`: `t` (game seconds; the `.log` file uses the same game seconds in its second column), `kind` (`move`, `fire`), `chosen`, bot `pos` (pixels, 64 per tile) and `dir`, `hp`, `blocked`, `shots` (shots fired so far), `inputs` (every input the table reads, plus on `move` lines the extras `enemy_dx`/`enemy_dy` = enemy offset in tiles, `path_len`, `still_seconds`, `wander_seconds`) and `scores` of every action (`null` = gated out). A line is written when the choice changes or after a second. The target choice (`player_bot_target.json`) is not traced per enemy: judge it from `enemy_dx/dy` and the log. ESCAPE and SWITCH TARGET events are only in the `.log`.
Runs are repeatable: the same tables give exactly the same result, so one run per level is enough. `tune_run.py` copies the AI tables from `Resources/` next to the exe before running (the game reads that copy).

## The loop
1. Pick ONE target level (number 1-23: 1-7 hand made, 8-23 generated) that is lost or timed out; first run all of 4-23 once (`--levels 4,5,...,23`) to see which are, and never pick a guard level (1,2,3) as the target.
2. Run it: `python tools/tune_run.py --levels 10` (about 2-40 s real time per run). It prints outcome (WON/LOST/TIMEOUT), game seconds, kills/total, shots per kill, and the files of the run.
   The result is the same every time for the same tables.
3. Read the trace `tune_traces/<level>_bot_*.jsonl` (one JSON line per decision: time `t`, `kind` move/fire, `chosen`, bot `pos`, `hp`, all `inputs`, and `scores` of every action, `null` = gated out) and the readable `.log` next to it (decisions with wall-clock time, `STUCK`, `ESCAPE`, `SWITCH TARGET`).
   Look for: long stretches of the same position (the bot is stuck), `hold`/`wait` chosen while an enemy is far, flipping between two actions every think, `shoot_wall` never chosen while a wall blocks, targets that never die.
4. Change one or two numbers in one table that explain what you saw. Edit the JSON (tabs, keep the structure) and run again.
5. Accept the change only if the target level improved (won, or more kills, or fewer game seconds) AND the guard levels `1,2,3` did not get worse. Otherwise restore the old values.
6. Append one line to `docs/AI_TUNING_LOG.md`: level, file, what you changed (old -> new), why (the trace evidence), result before -> after.
7. Next level.

## Metrics
Per run: outcome; kills/total; game seconds (lower is better when won); shots per kill (lower = better aim). A WON beats everything; then more kills; then less time. Do not trade a win on one level for a loss on another.

## Tools
- `python tools/tune_run.py --levels 10,15 [--bot smart|patrol|rush] [--max-time 300]` (game must be built: `tools\verify.ps1 -SkipFormat -TestMode none`).
- `python tools/utility_editor.py <table.json>` shows a table with curves and live scores (a person uses it; you edit the JSON).
- `docs/BOT_DECISIONS.md` explains each decision in words.

## Ask the user when
- an input or action you need does not exist in the catalog;
- two tables conflict or a level cannot be won by any table change you can think of (say what you saw);
- a run crashes, or two runs with the same tables differ.

## Labs (one per tuner)
Each tuner works in its own lab so runs, tables, traces and history never mix: `python tools/tune_lab.py create <name>` copies the built game and the current tables into `tune_labs/<name>`. Pass `--lab <name>` to `tune_run.py` and `tune_loop.py`; edit only `tune_labs/<name>/ai/player_bot_*.json`. A winner's tables are copied back with `python tools/tune_lab.py merge <name>`.
