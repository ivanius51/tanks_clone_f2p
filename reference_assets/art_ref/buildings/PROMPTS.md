# Building prompts

Save each result as `art_ref/buildings/<style>_<size>_<layer>.png` (size `2` or `4`; layers below).
Same pipeline as `art_ref/ground`: generate big, then downscale/clean into `Resources/textures/buildings/`.

A building is 3 stacked layers (holes are cut by transparency, so the upper layers need an alpha channel):

| layer | file suffix | alpha | purpose |
|---|---|---|---|
| interior | `_interior` | opaque | floor and props seen through holes; the pickup sits here |
| walls | `_walls` | transparent outside the footprint | wall ring seen from above |
| roof | `_roof` | transparent outside the footprint | roof with readable top-down details |
| front | `_front` | transparent outside the facade | straight-on facade for the 39 degree 3D look (windows, door) |

Sizes: `2` = small house, 2x2 tiles, generate at 512x512 (front 512x256).
`4` = large building, 4x4 tiles, generate at 1024x1024 (front 1024x512).
Replace `{SIZE}` below with:
- 2: `small single house, about 2 tiles square, 2 windows`
- 4: `large building, about 4 tiles square, 6 windows, two chimneys`

Styles: `city` (spring, brick house), `field` (summer, thatched farmhouse), `dirt` (autumn, penthouse lean-to shed and mud hut).

Negative prompt (if the tool has one): `perspective on top-down layers, tilted camera, horizon, cast shadows on the ground, ground texture, grass around, trees, vehicles, people, frame, border, text, watermark, vignette`

Common tail for top-down layers (interior, walls, roof):
`straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters)`

Common tail for the front layer:
`straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers`

## city (spring, brick)

`city_{2|4}_interior.png`
```text
{SIZE}, interior floor plan seen from above: worn wooden plank floor, a few scattered crates, a table and a rolled carpet, dust and small rubble, dim neutral light, opaque square image filling the whole canvas, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512 or 1024x1024
```

`city_{2|4}_walls.png`
```text
{SIZE}, wall ring of a red brick house seen from above: thick brick walls with mortar joints, inner edge visible as a darker band, square footprint filling the canvas, empty transparent centre is NOT wanted (centre filled with flat dark grey), transparent background outside the footprint, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters)
```

`city_{2|4}_roof.png`
```text
{SIZE}, gabled roof of a city house seen straight from above: dark red clay tiles in rows, a clear central ridge line, a brick chimney with a dark flue, a small skylight, a small door canopy on one edge, square footprint filling the canvas, transparent background outside the footprint, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters)
```

`city_{2|4}_front.png`
```text
{SIZE}, front facade of a red brick house: brick courses with mortar, dark framed windows with glass reflections, a wooden door in the centre, a stone sill and base course, flat top edge (the roof is a separate layer), transparent background, straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers
```

## field (summer, thatched farmhouse)

`field_{2|4}_interior.png`
```text
{SIZE}, rustic interior floor seen from above: packed earth and worn planks, straw bundles, a barrel, a wooden bench, warm light, opaque square image filling the whole canvas, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters)
```

`field_{2|4}_walls.png`
```text
{SIZE}, wall ring of a timber-framed farmhouse seen from above: whitewashed plaster between dark oak beams, thick walls with a darker inner edge, centre filled with flat dark brown, square footprint filling the canvas, transparent background outside the footprint, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters)
```

`field_{2|4}_roof.png`
```text
{SIZE}, hipped thatched roof seen straight from above: golden straw layers with visible bundles, four slopes meeting at a ridge, a small stone chimney, a bit of moss, square footprint filling the canvas, transparent background outside the footprint, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters)
```

`field_{2|4}_front.png`
```text
{SIZE}, front facade of a timber-framed farmhouse: whitewashed plaster, dark oak beams, small shuttered windows with flower boxes, a wooden plank door, a low stone base, flat top edge (the roof is a separate layer), transparent background, straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers
```

## dirt (autumn, penthouse shed and mud hut)

`dirt_{2|4}_interior.png`
```text
{SIZE}, dirt-floor interior seen from above: trodden dark soil, a pile of firewood, a broken cart wheel, a few sacks, a few fallen autumn leaves, opaque square image filling the whole canvas, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters)
```

`dirt_{2|4}_walls.png`
```text
{SIZE}, wall ring of a mud-brick hut seen from above: rough clay walls with straw bits and hairline cracks, thick with a darker inner edge, centre filled with flat dark brown, square footprint filling the canvas, transparent background outside the footprint, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters)
```

`dirt_{2|4}_roof.png`
```text
{SIZE}, single-slope penthouse lean-to roof of weathered grey-brown planks and patched tar paper, seen straight from above: parallel planks running down the slope, a higher ridge edge on one side, a few orange fallen leaves and moss, a small stovepipe, square footprint filling the canvas, transparent background outside the footprint, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters)
```

`dirt_{2|4}_front.png`
```text
{SIZE}, front facade of a mud-brick hut with a lean-to roof edge: rough clay wall, a crooked wooden door, one small window with a wooden shutter, a stone foundation, flat top edge (the roof is a separate layer), transparent background, straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers
```

## Variants to ask for in the same session

- `_damaged` roof (optional): same roof with 3 torn gaps and missing tiles, transparent through the gaps (game cuts holes itself, so only for reference).
- Desert and snow styles reuse city/field art tinted by the tileset grade until separate art exists.
