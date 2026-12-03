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
`Resources/configs/balance/ai/utility_catalog.json` lists every action id and input name the game knows (with a description). Use only those names: an unknown action is never used, an unknown input always reads 0. You may not add new inputs or actions (that needs code: ask).

## Honest rules (no cheating)
- Do not edit C++ code, level files, enemy tables (`tank_ai.json`, `enemy_*.json`), tank/weapon/bullet stats, the test runner, time limits, seeds or `player_bot.json` settings.
- Do not make the bot invulnerable, faster, or give it more ammo or health. Do not detect the test and behave differently. A tuned table must also play well in the normal game.
- Every change must have a reason in a trace (below); no random search without reading what happened.
- Keep numbers plain: weights 0 to 5, biases 0 to 3, one decimal.

## The loop
1. Pick ONE target level (number 1-23: 1-7 hand made, 8-23 generated). Start with a lost or timed out one.
2. Run it: `python tools/tune_run.py --levels 10` (about 2-10 s real time). It prints outcome (WON/LOST/TIMEOUT), game seconds, kills/total, shots per kill, and the files of the run.
   The run is deterministic: the same tables give the same result. Different levels use different seeds.
3. Read the trace `tune_traces/<level>_bot_*.jsonl` (one JSON line per decision: time `t`, `kind` move/fire, `chosen`, bot `pos`, `hp`, all `inputs`, and `scores` of every action, `null` = gated out) and the readable `.log` next to it (decisions with wall-clock time, `STUCK`, `ESCAPE`, `SWITCH TARGET`).
   Look for: long stretches of the same position (the bot is stuck), `hold`/`wait` chosen while an enemy is far, flipping between two actions every think, `shoot_wall` never chosen while a wall blocks, targets that never die.
4. Change one or two numbers in one table that explain what you saw. Edit the JSON (tabs, keep the structure) and run again.
5. Accept the change only if the target level improved (won, or more kills, or fewer game seconds) AND the check levels `1,2,10` did not get worse. Otherwise restore the old values.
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
- a run crashes or the result is not repeatable.
