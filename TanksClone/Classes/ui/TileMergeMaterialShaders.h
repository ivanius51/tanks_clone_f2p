#pragma once

namespace game::view::cocos
{
/** GLSL of the merged surfaces, the shader side of model::MergeMaterialPainter; used between the header and a main of ui/TileMergeShaders.h. */
inline constexpr const char* TileMergeGlslMaterials = R"GLSL(
// Where on a wall the pixel being painted is: on the front face (g_below texture units under the top edge, which lies at
// pattern line g_lip), or on the top within half a log of that edge.
float g_onFace = 0.0;
float g_below = 0.0;
float g_lip = 0.0;
float g_nearLip = 0.0;

// A row of bricks on a wall's top. A whole number of equal rows fills each tile (the nearest to the u_view.w size), so a
// wall starts with a whole row at its front edge and no row is cut short where tiles meet.
void topBrickRow(float v, out float row, out float inRow)
{
	float period = TU * u_patternScale / u_view.x;
	float depth = period / max(floor(period * u_view.w / TU + 0.5), 1.0);
	row = floor(v / depth);
	inRow = v - row * depth;
}

// Plaster shapes from the mask picture, read twice at scales whose periods do not line up (about 4 and 5.9 tiles), so the
// same patch does not come back on the next wall; the mix is sharpened again to keep the ragged edges, and lowered a little.
float plasterMask(float x, float y)
{
	float first = texture2D(u_wallMasks, fract(vec2(x, y) * 0.25)).r;
	float second = texture2D(u_wallMasks, fract(vec2(y, x) * 0.17 + vec2(0.37, 0.61))).r;
	return clamp((first * 0.55 + second * 0.45 - 0.5) * 1.5 + 0.47, 0.0, 1.0);
}

// Where old concrete has broken off, read the same two-scale way so neighbouring walls differ.
float concreteMask(float x, float y)
{
	float first = texture2D(u_wallMasks, fract(vec2(x, y) * 0.25 + vec2(0.11, 0.53))).g;
	float second = texture2D(u_wallMasks, fract(vec2(y, x) * 0.19 + vec2(0.71, 0.29))).g;
	return clamp((first * 0.55 + second * 0.45 - 0.5) * 1.5 + 0.5, 0.0, 1.0);
}

// A wall's surface detail at a point in texture units (channel: 0 brick, 1 concrete, 2 wood), as a multiplier around 1.
float wallDetail(vec2 at, int channel)
{
	vec4 texel = texture2D(u_wallDetail, fract(at / 128.0));
	float value = channel == 0 ? texel.r : (channel == 1 ? texel.g : texel.b);
	return mix(1.0, value * 2.0, u_wallDetailMix);
}

// Stretchers laid along the wall: on the top in rows across its depth, on the front in five courses; the first course is
// the side of the front row of the top, so joints and tone run over the edge.
vec3 brick(float u, float v, float x, float y, float edge)
{
	float pu = floor(u);
	float pv = floor(v);
	float width = 32.0;
	float row;
	float inRow;
	topBrickRow(v, row, inRow);
	float offset = mod(row, 2.0) * 16.0;
	if (g_onFace > 0.5)
	{
		float course = floor(g_below / 10.25);
		float lipRow;
		float unused;
		topBrickRow(g_lip - 1.0, lipRow, unused);
		inRow = g_below - course * 10.25;
		offset = mod(lipRow + course, 2.0) * 16.0;
		row = lipRow + course * 7.0;
	}
	float column = floor((u + offset) / width);
	float inColumn = u + offset - column * width;
	vec3 color;
	if (inRow < 1.6 || inColumn < 1.6)
	{
		float grain = (hash(vec2(pu, pv)) - 0.5) * 14.0;
		color = vec3(178.0, 170.0, 154.0) + grain;
	}
	else
	{
		float tone = 0.82 + hash(vec2(column, row)) * 0.34;
		float grain = (hash(vec2(pu, pv)) - 0.5) * 18.0 + (noise(vec2(u, v) * 0.15) - 0.5) * 16.0;
		// each brick is a little rounded: lit along its upper and left side, shaded on the others
		float light = inRow < 3.4 || inColumn < 3.2 ? 1.12 : (inColumn > width - 2.0 ? 0.86 : 1.0);
		color = vec3((150.0 * tone + grain) * light, (72.0 * tone + grain * 0.5) * light, (50.0 * tone + grain * 0.4) * light);
		if (u_wallDetailMix > 0.0)
		{
			// the clay's own detail, from a different spot of the picture for every brick
			vec2 spot = vec2(hash(vec2(column, row)), hash(vec2(row, column) + vec2(3.0, 11.0))) * 128.0;
			color *= wallDetail(vec2(inColumn, inRow) + spot, 0);
		}
	}
	float plaster = u_params2.y;
	float patchShape = u_wallMasksOn > 0.5 ? plasterMask(x, y) : noise(vec2(x * 1.5 + 5.0, y * 1.5 + 2.0));
	float patchValue = patchShape * 0.62 + edge * 0.5 + (noise(vec2(x, y) * 8.0) - 0.5) * 0.12;
	float limit = 1.0 - plaster * 0.55;
	if (patchValue <= limit)
	{
		return color;
	}
	float speck = (noise(vec2(x, y) * 14.0) - 0.5) * 26.0;
	float rim = patchValue - limit < 0.025 ? 0.72 : 1.0;
	return vec3(206.0 + speck, 190.0 + speck, 168.0 + speck) * rim;
}

// Old reinforced concrete: pale slabs, broken along a straight rebar mesh down to the pebbles and rusted steel.
vec3 stone(float u, float v, float x, float y)
{
	float grain = (hash(vec2(floor(u), floor(v))) - 0.5) * 14.0;
	float stain = noise(vec2(u, v) * 0.035 + vec2(23.0, 41.0));
	vec3 color = vec3(166.0, 164.0, 156.0) * (0.86 + stain * 0.26) + grain;
	if (u_wallDetailMix > 0.0)
	{
		color *= wallDetail(vec2(u, v), 1);
	}
	if (hash(floor(vec2(u, v) * 0.5) + vec2(7.0, 3.0)) > 0.955)
	{
		color *= 0.72;
	}
	float cracks = u_params2.z;
	// the bars run every half tile, dead straight
	float du = abs(mod(u, 32.0) - 16.0);
	float dv = abs(mod(v, 32.0) - 16.0);
	float bar = min(du, dv);
	float broken = u_wallMasksOn > 0.5 ? concreteMask(x, y) : noise(vec2(u, v) * 0.045);
	float damage = broken + (noise(vec2(u, v) * 0.22) - 0.5) * 0.3 - (1.0 - 0.55 * cracks);
	float reach = 3.0 + noise(vec2(u, v) * 0.17 + vec2(5.0, 9.0)) * 10.0;
	if (damage <= 0.0 || bar > reach)
	{
		// a rust stain bleeds through where the concrete still holds
		float bleed = clamp(1.0 - bar / 5.0, 0.0, 1.0) * clamp(damage * 6.0 + 0.8, 0.0, 1.0) * 0.35;
		return mix(color, vec3(128.0, 94.0, 68.0), bleed);
	}
	if (bar < 2.2)
	{
		vec3 rust = vec3(112.0, 62.0, 38.0) + grain * 1.6;
		return bar < 0.8 ? rust * 1.35 : rust;
	}
	if (damage < 0.025 || reach - bar < 1.2)
	{
		return color * 0.55;
	}
	vec2 pebble = floor((vec2(u, v) + (noise(vec2(u, v) * 0.3) - 0.5) * 3.0) / 4.0);
	float kind = hash(pebble + vec2(13.0, 29.0));
	vec3 stoneColor = kind < 0.35 ? vec3(72.0, 76.0, 84.0) : (kind < 0.6 ? vec3(104.0, 102.0, 98.0) : (kind < 0.68 ? vec3(134.0, 98.0, 78.0) : vec3(128.0, 122.0, 110.0)));
	return stoneColor + grain;
}

// A trunk seen from its side: round across, with bark grooves.
vec3 bark(float u, float v, float across, float radius, float tone)
{
	float round_ = sqrt(max(1.0 - across * across / (radius * radius), 0.0));
	float streak = (noise(vec2(u * 0.9, v * 0.07)) - 0.5) * 46.0;
	float lit = 0.5 + 0.55 * round_ - 0.12 * across / radius;
	vec3 color = (vec3(128.0, 82.0, 46.0) + streak) * tone * lit;
	if (u_wallDetailMix > 0.0)
	{
		// fibres run down the trunk
		color *= wallDetail(vec2(u * 2.0, g_below + v * 0.1), 2);
	}
	return color;
}

// The sawn end of a log: rings, a split, bark around, bulging towards the light from the upper left.
vec3 logEnd(vec2 off, float radius, vec2 id)
{
	float dist = length(off);
	float tone = 0.84 + hash(id + vec2(3.0, 50.0)) * 0.32;
	vec2 n = off / radius;
	float bump = 1.0 + dot(n, vec2(-0.6, -0.8)) * smoothstep(0.35, 1.0, dist / radius) * 0.42;
	if (dist > radius - 1.4)
	{
		return vec3(108.0, 68.0, 36.0) * tone * bump;
	}
	float ring = fract(dist / 2.1 + noise(off * 0.35 + id) * 0.35) < 0.3 ? 0.82 : 1.0;
	float split = abs(sin((atan(off.y, off.x + 0.001) - hash(id) * 6.28) * 0.5)) < 0.07 && dist > 1.0 ? 0.62 : 1.0;
	vec3 color = vec3(204.0, 150.0, 90.0) * tone * ring * split * bump;
	if (u_wallDetailMix > 0.0)
	{
		// sawn grain read around the centre, so its fibres and checks run out from the pith; a different spot for every log
		vec2 polar = vec2((atan(off.y, off.x + 0.001) / 6.2832 + 0.5) * 128.0, dist * 6.0);
		color *= mix(1.0, wallDetail(polar + id * 37.0, 2), 0.6);
	}
	return color;
}

float logRadius(vec2 id)
{
	return 6.5 + hash(id + vec2(21.0, 4.0)) * 1.4;
}

// Stacked logs: big ends with small ones filling the gaps on top; the front row's trunks hang down the face, tied with
// a nailed rope.
vec3 wood(float u, float v)
{
	float column = floor(u / 16.0);
	float across = u - column * 16.0 - 8.0;
	float gapColumn = floor((u + 8.0) / 16.0);
	float gapAcross = u + 8.0 - gapColumn * 16.0 - 8.0;
	if (g_onFace > 0.5)
	{
		float lipRow = floor(g_lip / rowDepth(16.0) + 0.5) - 1.0;
		float radius = logRadius(vec2(column, lipRow));
		float tone = 0.84 + hash(vec2(column, lipRow) + vec2(3.0, 50.0)) * 0.32;
		float small = 2.8 + hash(vec2(gapColumn, lipRow) + vec2(7.0, 91.0)) * 1.8;
		vec3 color = vec3(46.0, 28.0, 16.0);
		if (abs(across) < radius)
		{
			color = bark(u, v, across, radius, tone);
		}
		else if (abs(gapAcross) < small)
		{
			color = bark(u, v, gapAcross, small, tone * 0.72);
		}
		float rope = g_below - 27.0 - 2.5 * sqrt(max(1.0 - across * across / 64.0, 0.0));
		if (abs(rope) < 3.0)
		{
			float twist = fract((u + g_below * 1.6) / 4.5) < 0.38 ? 0.7 : 1.0;
			color = vec3(190.0, 164.0, 112.0) * twist * (1.0 - 0.35 * (rope + 3.0) / 6.0);
			if (mod(column, 2.0) < 0.5 && length(vec2(across, rope)) < 2.0)
			{
				color = rope + across < 0.0 ? vec3(196.0, 198.0, 205.0) : vec3(92.0, 94.0, 104.0);
			}
		}
		return color;
	}
	float depth = rowDepth(16.0);
	vec2 id = vec2(column, floor(v / depth));
	vec2 off = vec2(across, v - (id.y + 0.5) * depth);
	float radius = logRadius(id);
	if (length(off) < radius)
	{
		return logEnd(off, radius, id);
	}
	if (g_nearLip > 0.5 && off.y > 0.0 && abs(across) < radius)
	{
		// under the front row's ends their trunks already show
		return bark(u, v, across, radius, 0.84 + hash(id + vec2(3.0, 50.0)) * 0.32) * 0.72;
	}
	vec2 corner = vec2(gapColumn, floor(v / depth + 0.5));
	vec2 cornerOff = vec2(gapAcross, v - corner.y * depth);
	float small = 2.8 + hash(corner + vec2(7.0, 91.0)) * 1.8;
	if (g_nearLip < 0.5 && length(cornerOff) < small)
	{
		return logEnd(cornerOff, small, corner + vec2(40.0, 17.0));
	}
	return vec3(52.0, 32.0, 18.0);
}

vec3 water(float x, float y)
{
	float depth = noise(vec2(x, y) * 2.2);
	float warpX = (noise(vec2(x * 6.0 + 3.0, y * 6.0)) - 0.5) * 0.5;
	float warpY = (noise(vec2(x * 6.0, y * 6.0 + 7.0)) - 0.5) * 0.5;
	float ridgeA = max(1.0 - abs(noise(vec2(x * 9.0 + warpX, y * 9.0 + warpY)) * 2.0 - 1.0), 0.0);
	float ridgeB = max(1.0 - abs(noise(vec2(x * 15.0 - warpY, y * 15.0 + warpX)) * 2.0 - 1.0), 0.0);
	float glint = pow(ridgeA, 9.0) * 0.9 + pow(ridgeB, 12.0) * 0.5;
	float base = 0.75 + depth * 0.5;
	return vec3(22.0 * base + glint * 200.0, 98.0 * base + glint * 190.0, 168.0 * base + glint * 70.0);
}

vec3 forest(float x, float y)
{
	vec2 point = vec2(x, y) * 5.0;
	vec2 cell = floor(point);
	float nearest = 9.0;
	float second = 9.0;
	float tone = 0.0;
	for (int oy = -1; oy <= 1; ++oy)
	{
		for (int ox = -1; ox <= 1; ++ox)
		{
			vec2 n = cell + vec2(float(ox), float(oy));
			vec2 center = n + vec2(0.2 + hash(n + vec2(0.0, 31.0)) * 0.6, 0.2 + hash(n + vec2(57.0, 0.0)) * 0.6);
			float dist = length(point - center);
			if (dist < nearest)
			{
				second = nearest;
				nearest = dist;
				tone = hash(n + vec2(11.0, 5.0));
			}
			else if (dist < second)
			{
				second = dist;
			}
		}
	}
	float dome = clamp(1.0 - nearest * 1.15, 0.0, 1.0);
	float gap = clamp((second - nearest) * 2.5, 0.0, 1.0);
	float light = (0.55 + 0.7 * dome) * (0.45 + 0.55 * gap) * (0.8 + 0.4 * tone);
	float leaf = (noise(vec2(x, y) * 60.0) - 0.5) * 0.18;
	return vec3(40.0 + 40.0 * tone, 112.0 + 50.0 * tone, 38.0 + 22.0 * tone) * (light + leaf);
}

vec3 dirt(float x, float y)
{
	float large = noise(vec2(x, y) * 3.0);
	float fine = noise(vec2(x, y) * 18.0);
	float grit = hash(floor(vec2(x, y) * TU));
	float streak = noise(vec2(x * 5.0 + noise(vec2(x, y) * 11.0) * 2.0, y * 22.0));
	float shade = 0.72 + large * 0.4 + (fine - 0.5) * 0.28 + (grit - 0.5) * 0.12;
	vec3 color = vec3(150.0, 86.0, 62.0) * shade;
	if (streak > 0.7)
	{
		color *= vec3(1.18, 1.14, 1.1);
	}
	float puddle = noise(vec2(x * 4.0 + 40.0, y * 4.0 + 40.0));
	if (puddle > 0.68)
	{
		float wet = clamp((puddle - 0.68) * 6.0, 0.0, 1.0) * 0.35;
		color += (vec3(176.0, 118.0, 104.0) - color) * wet;
	}
	float blade = noise(vec2(x * 30.0 + 90.0, y * 30.0));
	if (blade > 0.84 && large < 0.42)
	{
		color = vec3(110.0, 160.0, 50.0);
	}
	return color;
}

vec3 road(float x, float y, float edge)
{
	float grain = (hash(floor(vec2(x, y) * TU)) - 0.5) * 26.0;
	float patchValue = (noise(vec2(x, y) * 4.0) - 0.5) * 16.0;
	float base = 62.0 + grain + patchValue;
	if (edge > 0.8 && edge < 0.9 && noise(vec2(x, y) * 25.0) > 0.12)
	{
		return vec3(214.0, 214.0, 208.0) + grain;
	}
	return vec3(base, base + 1.0, base + 2.0);
}

// Slot in the 2x2 materials atlas (0 water, 1 forest, 2 dirt, 3 road); x, y are in tiles. Blended with the procedural look by u_texture.x.
vec3 withTexture(vec3 procedural, float slot, float x, float y)
{
	if (u_texture.x <= 0.0)
	{
		return procedural;
	}
	const float Inset = 1.0 / 512.0;
	vec2 f = fract(vec2(x, y) / (slot == 1.0 ? u_texture.z : u_texture.y));
	vec2 origin = vec2(mod(slot, 2.0), floor(slot / 2.0)) * 0.5;
	vec3 sampled = texture2D(u_materials, origin + vec2(Inset) + f * (0.5 - 2.0 * Inset)).rgb * 255.0;
	return mix(procedural, sampled, u_texture.x);
}

float forestAlpha(float x, float y)
{
	const float Inset = 1.0 / 512.0;
	vec2 f = fract(vec2(x, y) / u_texture.z);
	return texture2D(u_materials, vec2(0.5, 0.0) + vec2(Inset) + f * (0.5 - 2.0 * Inset)).a;
}

// Leaf net drawn above the tanks; it is offset from the ground layer so the two do not line up.
vec4 canopyTexel(vec2 tile)
{
	const float Inset = 1.0 / 512.0;
	vec2 f = fract((tile + vec2(0.37, 0.61)) / u_canopyTiles);
	return texture2D(u_canopy, vec2(Inset) + f * (1.0 - 2.0 * Inset));
}

vec3 fillMaterial(int m, float x, float y, float edge)
{
	float u = x * TU;
	float v = y * TU;
	if (m == 0) { return brick(u, v, x, y, edge); }
	if (m == 1) { return stone(u, v, x, y); }
	if (m == 2) { return wood(u, v); }
	if (m == 3) { return withTexture(water(x, y), 0.0, x, y); }
	if (m == 4) { return withTexture(forest(x, y), 1.0, x, y); }
	if (m == 5) { return withTexture(dirt(x, y), 2.0, x, y); }
	return u_groundArt > 0.5 ? withTexture(road(x, y, edge), 3.0, x, y) : road(x, y, edge);
}
)GLSL";
} // namespace game::view::cocos
