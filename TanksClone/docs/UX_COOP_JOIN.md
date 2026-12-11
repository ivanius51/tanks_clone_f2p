# Local co-op: join and leave flow

One button in the pause menu, two quicker ways to join, and one global play mode. No lobby screen. Mockup: `docs/mockups/coop_pause_flow.svg`.

## Play mode (model, global)
`PlayMode { Solo, Local, Online, ... }`, kept in one place (the model) and read by the pause menu, the HUD and the game rules.
Only `Solo` and `Local` exist in the UI now; `Online` and the rest are declared so saves, replays and the netcode can name them later, and the menu never shows them.

## States of the co-op button (pause menu, between Resume and Options)
| Mode | Button text | Press does |
|---|---|---|
| Solo | `ADD PLAYER 2` | start listening |
| Solo, listening | `PRESS A BUTTON ON PLAYER 2'S DEVICE...` (no timeout) | cancel |
| Local, bound | `PLAYER 2: PAD 1  -  REMOVE` | unbind, back to Solo |
| Local, device lost | `PLAYER 2: PAD LOST  -  REMOVE` | unbind, back to Solo |

The same button never changes place, so the pause menu keeps its order and its focus.

## Where a player can join
1. **Pause menu button** (above): listens until a device answers or the main player cancels.
2. **During play, no menu:** an unbound gamepad that presses Start joins at once (the Solo player's Start still pauses, because that pad is bound). Works from the first frame of a level and while the level runs; the tank appears at the player's side with a short spawn flash. A keyboard set joins by pressing Enter (arrows set) or Tab (WASD set) the same way, when the main player does not use that set.
3. **Main menu:** a `PLAYERS: 1 / 2` toggle before Start Game; with 2, the level opens already listening (the same state as the button).
Joining outside the pause menu can be switched off (`Settings > Gameplay > Join during play`, default on), so a stray pad cannot add a tank by accident.

## Flow
```
 play --Esc/Start--> PAUSE
                       |
                       +-- [ADD PLAYER 2] --> LISTENING (until answered or cancelled)
                       |                         |  |  |
                       |            device press-+  |  +-- cancel: Esc / main pad B / mouse / touch
                       |                  |         |             |
                       |                  v         |             v
                       |   BOUND: slot 2 takes the device,   back to PAUSE, mode Solo
                       |   banner "Player 2 joined (pad 1)",
                       |   mode = Local, tank appears at the player's side on Resume
                       |
                       +-- [PLAYER 2: ... REMOVE] --> mode = Solo; tank 2 goes to the AI ally
                       |
                       +-- Resume --> play
 play, pad of player 2 unplugged --> auto PAUSE, banner "Player 2 disconnected"
                       Replug: slot keeps its place; Resume continues.   REMOVE: as above.
```

## Rules
1. **Who may join:** any device that is not bound yet and is not the main player's. A press from a bound device while listening is ignored.
2. **Keyboard:** the main player owns WASD and the arrows until a second keyboard player joins. Pressing the arrows (or WASD) while listening takes that set; the main player keeps the other.
3. **Cancel while listening:** no timeout, because the second player may need time to find a pad. It ends only by joining or by an explicit cancel from the main player's device (Esc or B), the mouse or touch, or by pressing the co-op button again. Never from the device that is trying to join, so its own B/Esc cannot cancel the join it is making.
4. **Leaving:** the tank is **handed to the auto AI** (the ally from the ally pickup), not destroyed. It keeps its health and slot colour, so leaving is never a punishment and the level goes on. Destroying it is not offered.
5. **Rejoin:** Add Player 2 again turns the AI tank back into a human one (same tank, same slot), no respawn.
6. **Solo again:** with no second human the camera, game-over rule and HUD behave exactly as in single play (the Solo path is unchanged).
7. **Not available:** on a device with no second input (a touch-only phone) the button is shown disabled with the line `NEEDS A SECOND KEYBOARD SET OR A GAMEPAD`.

## Screens
| Screen | Question it answers | Content |
|---|---|---|
| Pause menu | What can I do now? | the existing buttons plus the co-op button |
| Listening | Which device is player 2? | the same pause menu, the co-op row highlighted with a slow pulse (no countdown); no new window |
| Banner | Did it work? | one line, 2 s: `Player 2 joined (pad 1)` / `Player 2 left, AI takes over` |

## Edge cases
- No bound device left (all unplugged) while in Local: pause, same as one disconnect.
- Level restart keeps the mode and the bound devices.
- Main menu start: always Solo; co-op is joined from the pause menu (a main-menu "2 players" shortcut can reuse the same state later).
- Online (later): the same button row will show `INVITE FRIEND`; not built now.
- A third and fourth player repeat the row (`ADD PLAYER 3`), shown only after player 2 is in.

## Build order
1. `PlayMode` enum and `PlayerSlotMap` bind/unbind (model, tests) - input session.
2. Listening state in `InputManager`: the next unbound device that presses a button.
3. Pause menu row from `ui/menus/pause.json` (`"id": "coop"`, text and enabled state from the mode).
4. Spawn and hand-over: second tank at the player's side, AI takeover on leave.
