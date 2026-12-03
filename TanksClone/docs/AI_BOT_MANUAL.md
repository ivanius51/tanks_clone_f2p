# How the player bot plays (read this before changing a table)

The bot thinks about 10 times a second. Each table below is scored from the **inputs** the game gives it; the best allowed action wins (see the rules for the formula).

## What the bot sees (inputs in several tables)
- Own state: `hp_share` (1 = full health), `hp_lost` (share of health lost in the last ~4 s: "I am being hit"), `reload_left` (seconds until the next shot), `speed_factor` (1 = normal; lower while a side hit or a debuff slows the tank: it cannot dodge well, so cover or flee earlier).
- Enemies: `enemies_near` (tanks within 7 tiles), `enemies_alive` (all on the field), `nearest_tiles` (distance of the nearest), `exposed` (the nearest one is lined up with me: it can hit me), `enemy_slowed` (the nearest one is slowed: press the attack).
- Bullets: `threat` = an enemy bullet reaches me within 0.8 s.
- Path and walls: `path_available`, `blocked`, `shielded`, `lined_up`, `wall_ahead`, ...
- Pickups: `hp_missing`, `ammo_missing`, `repair_value`, `distance_tiles`, `enemy_tiles`, `under_wreck`.

## What the bot does (actions)
- **move table:** `path` (follow the route to the target), `straight`, `align`, `hold` (stand and shoot), `random` (when stuck), plus survival moves `dodge` (step out of an incoming bullet), `cover` (sidestep out of the enemy's line of fire), `flee` (drive away from the nearest enemy).
- **fire table:** `shoot_wall`, `shoot_enemy`, `wait`.
- **ability table:** `use_ability` (the shield or other skill: when to press it).
- **pickup table:** `go_pickup` (detour for a repair or ammo bonus; the bonus may lie under a wreck, which is shot away).
- **target table:** which enemy to attack; **escape table:** when to break out of being stuck.

## Why the bot dies and what to change
Read the lines `HIT:` and `DEATH:` in the log: each hit shows the health before and after, how many enemies were near, whether a bullet threatened, whether the bot was exposed, and what it was doing.
| What you see | What to change |
|---|---|
| Hits while `threat` is yes and the move is not `dodge` | raise the `dodge` weight or bias in the move table (it must beat `path`/`hold`) |
| Hits while `exposed` yes and `reload_left` > 0, bot holds | raise the `cover` weight, or lower `hold` bias, so it sidesteps while reloading |
| Death with `hp_share` low and enemies near | raise `flee` weight, or widen its `hp_share` range (`max`, e.g. 0.35 -> 0.5); make `go_pickup` stronger for `repair_value` |
| Many enemies near (`enemies_near` 3+) at a death | make `flee`/`cover` count `enemies_near` more; lower the weight of fighting on (`hold`) |
| Dies before any pickup is picked | raise `repair_value`, lower the `distance_tiles`/`enemy_tiles` gate in the pickup table |
| Ability never used before a death | lower the ability table's thresholds (`enemy_tiles`, add `hp_lost` or `enemies_near` weight) |
| Survives but times out / too slow | the survival actions are too eager: lower their weights, narrow their ranges |

A hard rule: when the bot is NOT invulnerable, a lost level is worse than a slow win. Change one idea at a time: first the action that should have won in the moments before the hit, then its neighbour.
