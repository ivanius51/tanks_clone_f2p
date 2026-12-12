# HUD spec: local co-op (2 players)

Join rules: `docs/UX_COOP_JOIN.md`. Mockups: `docs/mockups/coop_hud_layout.svg`, `docs/mockups/coop_join_hud_flow.svg`. Status: proposal, not implemented.

## Player goals
1. Read my own HP, ammo, reload and ability at a glance, without reading the other player's.
2. See the buttons of my own device.
3. Join without stopping the game, and see that it worked.
4. Solo play looks as it does today.

## Information hierarchy
| Priority | Item | Where |
|---|---|---|
| 1 | HP, ammo, reload | own panel |
| 2 | Ability and weapon switch, with button prompts | own panel |
| 3 | Which tank is mine | `P1` / `P2` tag over the tank and under the portrait, plus colour |
| 4 | Armor, damage, speed | own panel, dim |
| 5 | Level, enemies, score, coins (shared) | top bar |

## Layout
- Bottom bar, 1920 design width. P1 panel at the left, P2 panel its mirror at the right: same sizes and fonts, never scaled down.
- Panel, from the outer edge inwards: slot-colour edge, portrait (own tank's look), HP / ammo / reload bars, ability slot, switch button.
- The centre of the bar stays empty.
- P3 and P4 are out of scope.
- Text is at least 18 px at 1080p. The P2 text must stay readable at 720p; verify on a render.
- Menu hint bar in pause must not cover the HUD, and shows only actions the focused row has.

## States
| State | HUD |
|---|---|
| Solo | P1 panel. A spare connected pad adds a dim `Start: join as player 2` at the right (hidden when "Join during play" is off) |
| Listening (pause) | co-op row highlighted, keeps focus: `Press a movement key or a pad button. Esc / B cancels` |
| Joined | P2 panel appears; banner `Player 2 joined (pad 1)` for 2 s |
| Pad lost | auto pause; banner `Player 2 disconnected`; P2 panel greyed |
| Left | banner `Player 2 left, AI takes over`; P2 panel removed |

The banner never overlaps the level-name or script message: they queue.

## Over the tank
Small HP / ammo bars flip above the tank when it is near the bottom edge.

## Input
- Prompts follow the player's device and pad family (implemented).
- Pad joins with Start (implemented).
- Proposed: a keyboard half joins by holding Enter / Tab for 1 s, so a fire or switch press cannot add a tank by accident. Today one press joins.
- Proposed: `Settings > Gameplay > Join during play` (the model flag exists, default on).
- Proposed: Restart level, Main menu and Remove ask for confirmation.

## Accessibility
- Players differ by `P1` / `P2` text as well as colour.
- Bar text needs an outline or a darker fill (white on green / amber is weak).
- Focus has a mark an unfocused button never has.

## Acceptance
- At 1280x720 both players' HP and ammo are readable, and the two panels are the same size.
- A join, a disconnect and a leave each show their banner.
- With one player and no spare pad the HUD is unchanged.
- A WASD player pressing Enter once does not add player 2.

## Open questions
- Hold to join on the keyboard, or a confirmation?
- Do armor / damage / speed belong in combat, or only in pause?
