# Join a second player from the main menu (proposal)

Replaces the `PLAYERS: 1 / 2` toggle from `UX_COOP_JOIN.md`. Mockup: `docs/mockups/join_menu.svg`.

## Player goal
The second player sees that there is a seat for them, takes it with their own device, and both players see which device got it.

## Seat card
A second card under the garage card, the same width. It holds a copy of the garage tank in player 2's colour with its turret hatch open: a dark round hole where the hatch cap is. The empty hole reads as "nobody is driving".

| State | Card shows | Ways out |
|---|---|---|
| Free | dim tank, open hatch with a slow pulsing rim, `JOIN AS PLAYER 2`, icons of the free devices | click or tap the card; Start on a free pad |
| Confirm | popup over the menu (below) | join; cancel |
| Seated | full-colour tank, hatch closed, `PLAYER 2: PAD 1`, `LEAVE` | Leave |
| Pad lost | dim tank, open hatch, `PLAYER 2: PAD LOST` | replug; Leave |

The hatch closes in about 0.3 s on joining. That is the confirmation.

## Popup
- **Start on a free pad:** `Player 2?` with the pad number, `Join` (focused, so A on that pad confirms) and `Back`.
- **Card button:** `Who is player 2?`; any button of a free pad, or a movement key of the other keyboard half, joins at once. `Back` cancels.
- No timeout. While a popup is open the menu behind it takes no input.

## Rules
1. **Only Start asks to join.** Alone, a free pad's stick, d-pad and A still drive the menu.
2. **Keyboard:** the second keyboard player cannot join from the bare menu; they use the card button, then press a movement key of their half.
3. **Seated:** `Play` starts the level with both tanks. The seat is kept between levels.
4. The new pad can also press `Back` in the popup: alone, every device drives the menu.

## Layout
- Landscape: under the garage card, above `Credits`.
- Portrait: under the garage card, same width. Touch targets at least 48 dp.

## Accessibility
State is carried by text and by the hatch shape, not by colour alone. The pulse stops when reduced motion is on. The card is reachable by keyboard and pad focus, after the garage card.

## Acceptance checks
- Start on a free pad in the menu opens the popup with that pad's name.
- D-pad and A on a free pad do not open it.
- Cancel leaves the game in solo, with the card free.
- Confirming, then `Play`, spawns two tanks.
- Unplugging the seated pad in the menu shows `PAD LOST` and does not block `Play`; player 1 then plays alone.
