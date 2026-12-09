# Building prompts (complete, ready to paste)

Save each result as `art_ref/buildings/<style>_<size>_<layer>.png`, then import it:
`py -3 reference_assets	oolsuilding_import.py <layer> <image> <style> <size>`

Layers: `interior` (opaque, floor only), `walls` (ring), `roof`, `front` (3D look facade). Sizes: `2` = 2x2 tiles, `4` = 4x4 tiles.
Generate the four layers of one building in one session from the same base image if the tool allows, so footprints match.
All layers fill the image edge to edge (no inset margin); the game stacks interior, walls, roof and cuts holes by transparency.

Negative prompt (if the tool has one): `perspective on top-down layers, tilted camera, horizon, cast shadows on the ground, ground texture, grass around, trees, vehicles, people, frame, border, text, watermark, vignette, door gap in the wall ring, dormers, overhang, inset margin`

## city (spring, brick house)

### city 2x2
`city_2_interior.png`
```text
small single house, about 2 tiles square, 2 windows, interior floor seen from above: worn wooden plank floor, a few scattered crates, a table and a rolled carpet, dust and small rubble, dim neutral light, floor only, no walls, no windows, floor planks running right to every edge of the image, opaque square image filling the whole canvas, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512
```

`city_2_walls.png`
```text
small single house, about 2 tiles square, 2 windows, wall ring of the building seen from above: red brick walls with mortar joints and a darker inner edge band, centre filled with flat dark grey #222222, closed ring with no door gap, the ring touches all four edges of the image with no inset margin, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512
```

`city_2_roof.png`
```text
small single house, about 2 tiles square, 2 windows, gabled roof of dark red clay tiles in rows, a clear central ridge line, a brick chimney with a dark flue, a small skylight seen straight from above, the roof body touches all four edges of the image, no dormers, no canopy, no overhang, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512
```

`city_2_front.png`
```text
small single house, about 2 tiles square, 2 windows, front facade of a red brick house: brick courses with mortar, dark framed windows with glass reflections, a wooden door in the centre, a stone sill and base course, flat top edge, the facade touches the left, right and top edges of the image, plain flat magenta #FF00FF background, straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers, 512x256
```


### city 4x4
`city_4_interior.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, interior floor seen from above: worn wooden plank floor, a few scattered crates, a table and a rolled carpet, dust and small rubble, dim neutral light, floor only, no walls, no windows, floor planks running right to every edge of the image, opaque square image filling the whole canvas, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 1024x1024
```

`city_4_walls.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, wall ring of the building seen from above: red brick walls with mortar joints and a darker inner edge band, centre filled with flat dark grey #222222, closed ring with no door gap, the ring touches all four edges of the image with no inset margin, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 1024x1024
```

`city_4_roof.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, gabled roof of dark red clay tiles in rows, a clear central ridge line, a brick chimney with a dark flue, a small skylight seen straight from above, the roof body touches all four edges of the image, no dormers, no canopy, no overhang, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 1024x1024
```

`city_4_front.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, front facade of a red brick house: brick courses with mortar, dark framed windows with glass reflections, a wooden door in the centre, a stone sill and base course, flat top edge, the facade touches the left, right and top edges of the image, plain flat magenta #FF00FF background, straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers, 1024x512
```


## field (summer, thatched farmhouse)

### field 2x2
`field_2_interior.png`
```text
small single house, about 2 tiles square, 2 windows, interior floor seen from above: packed earth and worn plank floor, straw bundles, a barrel, a wooden bench, warm light, floor only, no walls, no windows, floor planks running right to every edge of the image, opaque square image filling the whole canvas, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512
```

`field_2_walls.png`
```text
small single house, about 2 tiles square, 2 windows, wall ring of the building seen from above: whitewashed plaster walls between dark oak beams with a darker inner edge band, centre filled with flat dark brown #2a1f16, closed ring with no door gap, the ring touches all four edges of the image with no inset margin, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512
```

`field_2_roof.png`
```text
small single house, about 2 tiles square, 2 windows, hipped thatched roof of golden straw layers with visible bundles, four slopes meeting at a ridge, a small stone chimney, a bit of moss seen straight from above, the roof body touches all four edges of the image, no dormers, no canopy, no overhang, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512
```

`field_2_front.png`
```text
small single house, about 2 tiles square, 2 windows, front facade of a timber-framed farmhouse: whitewashed plaster, dark oak beams, small shuttered windows with flower boxes, a wooden plank door, a low stone base, flat top edge, the facade touches the left, right and top edges of the image, plain flat magenta #FF00FF background, straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers, 512x256
```


### field 4x4
`field_4_interior.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, interior floor seen from above: packed earth and worn plank floor, straw bundles, a barrel, a wooden bench, warm light, floor only, no walls, no windows, floor planks running right to every edge of the image, opaque square image filling the whole canvas, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 1024x1024
```

`field_4_walls.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, wall ring of the building seen from above: whitewashed plaster walls between dark oak beams with a darker inner edge band, centre filled with flat dark brown #2a1f16, closed ring with no door gap, the ring touches all four edges of the image with no inset margin, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 1024x1024
```

`field_4_roof.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, hipped thatched roof of golden straw layers with visible bundles, four slopes meeting at a ridge, a small stone chimney, a bit of moss seen straight from above, the roof body touches all four edges of the image, no dormers, no canopy, no overhang, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 1024x1024
```

`field_4_front.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, front facade of a timber-framed farmhouse: whitewashed plaster, dark oak beams, small shuttered windows with flower boxes, a wooden plank door, a low stone base, flat top edge, the facade touches the left, right and top edges of the image, plain flat magenta #FF00FF background, straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers, 1024x512
```


## dirt (autumn, penthouse shed and mud hut)

### dirt 2x2
`dirt_2_interior.png`
```text
small single house, about 2 tiles square, 2 windows, interior floor seen from above: trodden dark soil floor, a pile of firewood, a broken cart wheel, a few sacks, a few fallen orange autumn leaves, floor only, no walls, no windows, floor planks running right to every edge of the image, opaque square image filling the whole canvas, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512
```

`dirt_2_walls.png`
```text
small single house, about 2 tiles square, 2 windows, wall ring of the building seen from above: rough mud-brick clay walls with straw bits and hairline cracks and a darker inner edge band, centre filled with flat dark brown #2a1f16, closed ring with no door gap, the ring touches all four edges of the image with no inset margin, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512
```

`dirt_2_roof.png`
```text
small single house, about 2 tiles square, 2 windows, single-slope penthouse lean-to roof of weathered grey-brown planks and patched tar paper, parallel planks running down the slope, a higher ridge edge on one side, a few orange fallen leaves and moss, a small stovepipe seen straight from above, the roof body touches all four edges of the image, no dormers, no canopy, no overhang, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 512x512
```

`dirt_2_front.png`
```text
small single house, about 2 tiles square, 2 windows, front facade of a mud-brick hut with a lean-to roof edge: rough clay wall, a crooked wooden door, one small window with a wooden shutter, a stone foundation, flat top edge, the facade touches the left, right and top edges of the image, plain flat magenta #FF00FF background, straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers, 512x256
```


### dirt 4x4
`dirt_4_interior.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, interior floor seen from above: trodden dark soil floor, a pile of firewood, a broken cart wheel, a few sacks, a few fallen orange autumn leaves, floor only, no walls, no windows, floor planks running right to every edge of the image, opaque square image filling the whole canvas, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 1024x1024
```

`dirt_4_walls.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, wall ring of the building seen from above: rough mud-brick clay walls with straw bits and hairline cracks and a darker inner edge band, centre filled with flat dark brown #2a1f16, closed ring with no door gap, the ring touches all four edges of the image with no inset margin, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 1024x1024
```

`dirt_4_roof.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, single-slope penthouse lean-to roof of weathered grey-brown planks and patched tar paper, parallel planks running down the slope, a higher ridge edge on one side, a few orange fallen leaves and moss, a small stovepipe seen straight from above, the roof body touches all four edges of the image, no dormers, no canopy, no overhang, plain flat magenta #FF00FF background, straight top-down view, 90 degrees, no perspective, flat even lighting, no cast shadows, no border, no vignette, no text, painterly hand-painted game art, consistent small detail scale (about 30 meters), 1024x1024
```

`dirt_4_front.png`
```text
large building, about 4 tiles square, 6 windows, two chimneys, front facade of a mud-brick hut with a lean-to roof edge: rough clay wall, a crooked wooden door, one small window with a wooden shutter, a stone foundation, flat top edge, the facade touches the left, right and top edges of the image, plain flat magenta #FF00FF background, straight-on facade view, orthographic, no perspective, flat even lighting, no cast shadows, no ground, no border, no text, painterly hand-painted game art, same detail scale as the top-down layers, 1024x512
```

