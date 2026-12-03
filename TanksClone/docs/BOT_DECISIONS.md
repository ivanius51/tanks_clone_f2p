# Player bot (auto AI) decisions

Code: `Classes/game/ai/PlayerBot.cpp` (decisions), `AiQueries.cpp` (path grid, path, "what is ahead"). Watch it live with F4; every decision also goes to `bot_<date>_<time>.log` next to the exe.

## Every frame (`Update`)
| Situation | Action |
|---|---|
| no movement for 2.5 s | random move for 0.7 s (`ESCAPE`) |
| wall ahead and (enemy within 4 tiles or blocked for 1.5 s) and no stone shielding it | shoot |
| wall ahead, none of that | wait: the wall may be shot away by the enemy or the enemy may move |
| enemy lined up in front, not behind stone | shoot; enemy within 2 tiles and nearly in line is shot too |
| enemy within ability range | use the secondary ability |

## Every think (0.25 s; 0.04 s while following a path)
| Situation | Move |
|---|---|
| blocked | path (walls it may break cost 4 cells) or random |
| not lined up with the enemy | along the minor axis; after going round stone, keep to the path |
| lined up but stone between | follow the path round it |
| lined up, facing, within hold distance | stop; after ~4 s of holding, step sideways for ~1.5 s |
| lined up | move straight towards the enemy |
| no enemies | back to the home row |

Path steps first centre the tank in its cell (8 px to start, 2.5 px to finish), otherwise its side catches the next wall.

## Not done yet
Leading a moving enemy (move one tile ahead, turn, shoot), waiting instead of turning for 4-5 s, shooting walls for cover only when something can hit the bot's back.

## Utility table (first slice)
`model::UtilityTable` (`Classes/model/ai/UtilityTable.*`, pure model) scores actions from named inputs: score = bias + sum(weight * curve(input)); a `gate` consideration removes the action when its share is 0; the best allowed action wins, the current one gets a stickiness bonus. It is edited as JSON (`Resources/configs/balance/ai/player_bot_utility.json`) and saved with `ToJson`.
Used so far: the bot's "shoot the wall or wait" choice (inputs `wall_ahead`, `not_shielded`, `enemy_tiles`, `blocked_seconds`). Next: move choice, hold/approach, enemy tactics.

## Tables in use
| File | Decision |
|---|---|
| `player_bot_utility.json` | fire: `shoot_wall`, `shoot_enemy`, `wait` |
| `player_bot_move.json` | move: `path`, `random`, `align`, `straight`, `hold`, `retreat`, `idle` |
| `player_bot_ability.json` | `use_ability` / `hold_ability` |
| `player_bot_weapon.json` | `switch_weapon` / `keep_weapon` |
| `enemy_tactics.json` | enemy tactic by priority: forced base, retreat, guard drop, base, hunt camper, flank, pin, chase, wander (rolls stay in `tank_ai.json`) |

`utility_catalog.json` names every action and input for `tools/utility_editor.py`. Still in code: random escape, target choice, path following, enemy shooting and dodge/cover.
