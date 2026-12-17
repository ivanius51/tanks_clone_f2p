# Tank art prompts (Nano Banana)

Prompts for the new player-tank art in the new style. Rules that match `ART_GUIDE.md`:
the tank faces **up**, light comes from the **top left**, every part is a separate transparent PNG on the **same canvas**
(HD 48x58 px, SD 24x29 px; generate at 4x, 192x232 px, then downscale), and nothing is baked in that the game adds itself
(shadow, tracks, damage).

Attach the current frames as references (`art_current_player.zip`, `parts_sheet.png`) and say "keep this exact silhouette, size and camera".

## Lessons from the first result (2026-12-16)

The first all-in-one sheet gave good hull variants and a good white base, but:

- The hatch frames were drawn in 3/4 perspective (a lid seen from the side), not from straight above, and each frame has a
  different size and position, so they cannot play as an animation.
- The background was white, not transparent (the model cannot output alpha), and parts have different scales.
- The turret still has two dots, and the assembled tank used a different camera than the parts.
- One prompt asked for too many things; the model laid out a sheet instead of keeping a fixed canvas.

Rules from now on:

1. **One asset per image, edit instead of redraw.** Make one master image, then ask the model to *edit* it
   ("change only the hatch, keep everything else pixel identical"). Frames of one animation must all be edits of one master.
2. **Flat colour background:** "plain pure magenta #FF00FF background" (cut it out afterwards with `cut_sheet.py`), never "transparent".
3. **Say "orthographic, straight down, no perspective, no side view of any part".** A lid is drawn flat from above: an
   ellipse that shrinks toward its hinge, not a lid standing up.
4. **Fix the layout in words:** "one object, centred, filling 80% of the canvas, square canvas".
5. **Keep the camera of the attached reference.** Attach the master or the current frame with every request.

## Common style line (start every prompt with it)

> Top-down 2D game sprite of a small cartoon tank part, seen from directly above, light from the top left, soft painted
> shading with a thin dark outline, clean readable shapes, no text, no background (transparent), no drop shadow, centred on a
> 192x232 px canvas, same camera and proportions as the attached reference.

## 1. Open hatch (replaces the two small round dots on the dome)

> [style line] The round turret dome, gun barrel pointing up. The large hatch on the right side of the dome is OPEN: a dark
> round opening with a raised metal rim and a slightly lifted lid hinged on one side, a deep black interior with a faint
> warm glow. Remove the small second dot. Base colour a light neutral white-grey (see 3).

## 2. Hatch closing animation (6 frames)

Do this as 6 separate edits of the same master (the open-hatch turret from 1), one image per frame, never one strip:

> Attached: the turret dome with the open hatch. Edit ONLY the hatch lid; keep the dome, the barrel, the outline, the colours
> and the position pixel identical. Seen straight from above, orthographic, no perspective. Pure magenta #FF00FF
> background. Lid state: <1 fully open, a dark round hole with the lid folded back flat beside it | 2 lid a quarter closed, a
> narrow lid swung over the hole | 3 lid half closed, half the hole visible | 4 lid three quarters closed, a thin dark
> crescent left | 5 lid just touching the rim, no dark visible | 6 fully closed, flat lid with a small handle>.

Lid hinged on the outer (right) edge of the hatch in every frame. After generating, check the six frames on top of each
other; any frame where the dome moved is regenerated.

Use: open on the profile screen and when the tank is idle, close it when the tank starts a level (names: `player_tank_hatch_01..06`).

## 3. White base for tinting

> [style line] The tank hull (separate image) and the turret dome (separate image) painted in a light neutral white-grey
> with full shading and highlights, so that multiplying it by any colour keeps the form. No colour except the yellow front
> stripe on the hull and the dark vents. No green.

Note for the programmers: the game now recolours a green mask. A white-grey base needs the recolour shader to tint by
luminance instead of by green, which is a small change in `LitFragment` (`u_recolor`); say when the art is ready.

## 4. Hull variants (same silhouette, only the surface changes)

Generate each as its own image, same canvas, light white-grey base:

1. **Clean**: fresh paint, rivets, a thin edge highlight.
2. **Dirty**: dust and mud splashes on the lower half, darker at the corners.
3. **Scratched**: fine light scratches on the paint, a worn edge.
4. **Cracked**: a few long dark cracks and a chipped edge, paint flaking.
5. **Shot up**: three or four bullet dents with bright metal rims and dark centres, one small scorch mark.

> [style line] The tank hull body only (no turret, no tracks), a flat plate seen from above with two rows of rivets and a
> yellow front stripe, variant: <clean | dirty | scratched | cracked | shot up>. Keep the outline identical to the reference.

## 5. Damage overlays (what the game draws over the hull today)

The game clips these to the tank's outline, so they can be a full square, but the pattern must sit inside the middle.
Current sizes (HD): `damage_cracks_1..3` 64x64, `damage_dirt` 64x64, `damage_hole` 14x14; the current frames are in
`art_current.zip` and `overlays_sheet.png`.

- **Cracks, 3 stages:** `damage_cracks_1` a few hairline cracks at one corner, `_2` the same cracks longer with new ones,
  `_3` a web of deep cracks across the plate. Each stage contains the one before it.
  > [style line] A transparent overlay, 256x256 px: dark jagged cracks with a thin light edge, stage <1|2|3> of 3.
- **Dirt / mood:** a soft mud and dust layer.
  > [style line] A transparent overlay, 256x256 px: brown mud and dust splatter, thicker at the edges and clear in the middle.
- **Bullet hole (one small sprite, the game places several):**
  > [style line] A single bullet hole in metal, 64x64 px: a dark round dent with a torn bright metal rim and 2 or 3 short
  > cracks, transparent background.
- **Optional:** a second hole size and a scorch mark (`damage_scorch`) for bigger hits.
