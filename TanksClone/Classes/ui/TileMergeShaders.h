#pragma once

namespace game::view::cocos
{
/**
 * GLSL of the GPU wall merge: the same look as model::TileMergeBaker, painted per screen pixel from two small field
 * textures (the 7 material values of every field cell). GLSL 1.10 / ES 2 only (no integer operations), so the hash is
 * a float hash and the noise differs from the CPU baker's; shapes, edges, faces and shadows follow the same formulas.
 * The text is split in parts because some compilers limit the length of one string literal.
 */
inline constexpr const char* TileMergeGlslHeader = R"GLSL(
#ifdef GL_ES
precision highp float;
#endif
varying vec2 v_texCoord;
uniform sampler2D u_field0;
uniform sampler2D u_field1;
uniform vec2 u_cells;
uniform vec4 u_params0;
uniform vec4 u_params1;
uniform vec4 u_params2;
uniform vec3 u_overlayColor;
uniform vec3 u_seasonMul0;
uniform vec3 u_seasonMul1;
uniform vec3 u_seasonMul2;
uniform vec3 u_seasonMul3;
uniform vec4 u_seasonMix0;
uniform vec4 u_seasonMix1;
uniform vec4 u_seasonMix2;
uniform vec4 u_seasonMix3;
uniform vec2 u_seedOffset;
uniform vec4 u_hardA;
uniform vec4 u_hardB;
uniform vec4 u_sharpA;
uniform vec4 u_sharpB;
uniform vec4 u_shadow;
uniform vec4 u_edge;
uniform vec4 u_floorLight;
uniform float u_patternScale;
uniform sampler2D u_materials;
uniform vec3 u_texture;
uniform sampler2D u_canopy;
uniform float u_canopyTiles;
uniform float u_groundArt;
uniform sampler2D u_walls;
// top squash, front squash, rise of the walls above their tiles in texture units
uniform vec3 u_view;

const float TU = 64.0;

float hash(vec2 p)
{
	vec3 q = fract(vec3(p.x + u_seedOffset.x, p.y + u_seedOffset.y, p.x + u_seedOffset.y) * vec3(0.1031, 0.1030, 0.0973));
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float noise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = p - i;
	f = f * f * (3.0 - 2.0 * f);
	float a = hash(i);
	float b = hash(i + vec2(1.0, 0.0));
	float c = hash(i + vec2(0.0, 1.0));
	float d = hash(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void cellValues(float c, float r, out vec4 a, out vec4 b)
{
	if (c < 0.0 || r < 0.0 || c >= u_cells.x || r >= u_cells.y)
	{
		a = vec4(0.0);
		b = vec4(0.0);
		return;
	}
	vec2 uv = (vec2(c, r) + 0.5) / u_cells;
	a = texture2D(u_field0, uv);
	b = texture2D(u_field1, uv);
}

float sumAt(float c, float r)
{
	vec4 a;
	vec4 b;
	cellValues(c, r, a, b);
	return min(a.x + a.y + a.z + a.w + b.x + b.y + b.z, 1.0);
}

float rounded(float t, float r)
{
	return t + (t * t * (3.0 - 2.0 * t) - t) * r;
}

float coverage(vec2 p, float roundness)
{
	vec2 uv = p - 0.5;
	vec2 c = floor(uv);
	vec2 f = uv - c;
	float fu = rounded(f.x, roundness);
	float fv = rounded(f.y, roundness);
	float a = sumAt(c.x, c.y);
	float b = sumAt(c.x + 1.0, c.y);
	float d = sumAt(c.x, c.y + 1.0);
	float e = sumAt(c.x + 1.0, c.y + 1.0);
	return (a * (1.0 - fu) + b * fu) * (1.0 - fv) + (d * (1.0 - fu) + e * fu) * fv;
}

float squareCoverage(vec2 p)
{
	vec2 uv = p - 0.5;
	vec2 c = floor(uv);
	vec2 f = uv - c;
	float nearRow = f.y < 0.5 ? c.y : c.y + 1.0;
	float nearColumn = f.x < 0.5 ? c.x : c.x + 1.0;
	float horizontal = sumAt(c.x, nearRow) * (1.0 - f.x) + sumAt(c.x + 1.0, nearRow) * f.x;
	float vertical = sumAt(nearColumn, c.y) * (1.0 - f.y) + sumAt(nearColumn, c.y + 1.0) * f.y;
	return min(horizontal, vertical);
}

float comp(vec4 a, vec4 b, int m)
{
	if (m == 0) { return a.x; }
	if (m == 1) { return a.y; }
	if (m == 2) { return a.z; }
	if (m == 3) { return a.w; }
	if (m == 4) { return b.x; }
	if (m == 5) { return b.y; }
	return b.z;
}

float hardOf(int m)
{
	return comp(u_hardA, u_hardB, m);
}

float sharpOf(int m)
{
	return comp(u_sharpA, u_sharpB, m);
}

bool isFloor(int m)
{
	return m >= 3;
}

// The rows of a wall's top in pattern units: close to the wanted depth, a whole number of them to a tile on screen.
float rowDepth(float wanted)
{
	float period = TU * u_patternScale / u_view.x;
	return period / max(floor(period / wanted + 0.5), 1.0);
}
)GLSL";

inline constexpr const char* TileMergeGlslMaterials = R"GLSL(
// Where on a wall the pixel being painted is: on the front face (g_below texture units under the top edge, which lies at
// pattern line g_lip), or on the top within half a log of that edge.
float g_onFace = 0.0;
float g_below = 0.0;
float g_lip = 0.0;
float g_nearLip = 0.0;

// Stretchers laid along the wall: on the top in rows across its depth, on the front in five courses; the first course is
// the side of the front row of the top, so joints and tone run over the edge.
vec3 brick(float u, float v, float x, float y, float edge)
{
	float pu = floor(u);
	float pv = floor(v);
	float width = 32.0;
	float depth = rowDepth(32.0);
	float row = floor(v / depth);
	float inRow = v - row * depth;
	float offset = mod(row, 2.0) * 16.0;
	if (g_onFace > 0.5)
	{
		float course = floor(g_below / 10.25);
		inRow = g_below - course * 10.25;
		float lipRow = floor(g_lip / depth + 0.5) - 1.0;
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
	}
	float plaster = u_params2.y;
	float patchValue = noise(vec2(x * 1.5 + 5.0, y * 1.5 + 2.0)) * 0.62 + edge * 0.5 + (noise(vec2(x, y) * 8.0) - 0.5) * 0.12;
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
	if (hash(floor(vec2(u, v) * 0.5) + vec2(7.0, 3.0)) > 0.955)
	{
		color *= 0.72;
	}
	float cracks = u_params2.z;
	// the bars run every half tile, dead straight
	float du = abs(mod(u, 32.0) - 16.0);
	float dv = abs(mod(v, 32.0) - 16.0);
	float bar = min(du, dv);
	float damage = noise(vec2(u, v) * 0.045) + (noise(vec2(u, v) * 0.22) - 0.5) * 0.3 - (1.0 - 0.55 * cracks);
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
	return (vec3(128.0, 82.0, 46.0) + streak) * tone * lit;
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
	return vec3(204.0, 150.0, 90.0) * tone * ring * split * bump;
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

inline constexpr const char* TileMergeGlslColorMain = R"GLSL(
float edgeLightShade(vec2 p, float light, float dark)
{
	if (light <= 0.0 && dark <= 0.0)
	{
		return 1.0;
	}
	vec2 toLight = u_edge.xy * (u_floorLight.w / TU * u_params0.y);
	if (coverage(p + toLight, u_params1.x) < u_params0.z)
	{
		return 1.0 + light;
	}
	return coverage(p - toLight, u_params1.x) < u_params0.z ? 1.0 - dark : 1.0;
}

// How far down the wall's front face this point is (0 at the cap, 1 at the ground); -1 on the top.
float facePosition(vec2 p)
{
	if (u_params2.x <= 0.0)
	{
		return -1.0;
	}
	float roundness = u_params1.x;
	float threshold = u_params0.z;
	float face = u_params2.x / TU * u_params0.y;
	if (coverage(vec2(p.x, p.y + face), roundness) >= threshold)
	{
		return -1.0;
	}
	float nearEnd = 0.0;
	float farEnd = face;
	for (int s = 0; s < 5; ++s)
	{
		float middle = (nearEnd + farEnd) * 0.5;
		if (coverage(vec2(p.x, p.y + middle), roundness) >= threshold)
		{
			nearEnd = middle;
		}
		else
		{
			farEnd = middle;
		}
	}
	return clamp(1.0 - (nearEnd + farEnd) * 0.5 / face, 0.0, 1.0);
}

// A lit lip, an evenly shaded side and a dark line where it meets the ground.
float faceShade(float position)
{
	if (position < 0.06)
	{
		return 1.2;
	}
	if (position < 0.9)
	{
		return 0.7 - 0.22 * (position - 0.06) / 0.84;
	}
	return 0.26;
}

void main()
{
	const float ForestReach = 0.55;
	vec2 screen = v_texCoord * u_cells;
	vec2 p = screen;
	float roundness = u_params1.x;
	float thresholdSample = u_params0.w;
	if (u_view.z > 0.0)
	{
#ifdef OVERHANG
		if (coverage(screen, roundness) >= u_params0.z)
		{
			gl_FragColor = vec4(0.0);
			return;
		}
#endif
		// a wall pixel above its tile is painted from the tile it stands on
		vec2 foot = screen + vec2(0.0, u_view.z / TU * u_params0.y);
		if (coverage(foot, roundness) > coverage(screen, roundness) + 0.001)
		{
			p = foot;
		}
	}
	vec2 uv = p - 0.5;
	vec2 c = floor(uv);
	vec2 f = uv - c;
	float smoothCover = coverage(p, roundness);
	float squareCover = squareCoverage(p);
	if (max(smoothCover, squareCover) < thresholdSample - 0.12 - ForestReach)
	{
		gl_FragColor = vec4(0.0);
		return;
	}
	vec2 jitter = vec2(noise(p * 3.1) - 0.5, noise(p * 3.1 + vec2(17.0, 5.0)) - 0.5) * 0.9;
	vec4 a00; vec4 b00; vec4 a10; vec4 b10; vec4 a01; vec4 b01; vec4 a11; vec4 b11;
	cellValues(c.x, c.y, a00, b00);
	cellValues(c.x + 1.0, c.y, a10, b10);
	cellValues(c.x, c.y + 1.0, a01, b01);
	cellValues(c.x + 1.0, c.y + 1.0, a11, b11);
	float best = -1.0;
	int material = 0;
	vec4 floorShare = vec4(0.0); // water, forest, dirt, road
	for (int m = 0; m < 7; ++m)
	{
		float hard = hardOf(m);
		float reach = min(hard * 3.0, 1.0);
		float occupancy = (comp(a00, b00, m) * (1.0 - f.x) + comp(a10, b10, m) * f.x) * (1.0 - f.y) + (comp(a01, b01, m) * (1.0 - f.x) + comp(a11, b11, m) * f.x) * f.y;
		float mixed = occupancy * (1.0 - hard);
		if (m == 3) { floorShare.x = occupancy; }
		else if (m == 4) { floorShare.y = occupancy; }
		else if (m == 5) { floorShare.z = occupancy; }
		else if (m == 6) { floorShare.w = occupancy; }
		if (hard > 0.0)
		{
			vec4 sa;
			vec4 sb;
			vec2 stepCell = floor(p + jitter * reach);
			cellValues(stepCell.x, stepCell.y, sa, sb);
			mixed += comp(sa, sb, m) * hard;
		}
		if (mixed > best)
		{
			best = mixed;
			material = m;
		}
	}
	float sharp = sharpOf(material);
	float cover = smoothCover * (1.0 - sharp) + squareCover * sharp;
	// a textured forest has no outline of its own cells: it fades by the smooth coverage alone, well past its border
	bool leafy = material == 4 && u_texture.x > 0.0;
#ifdef CANOPY
	leafy = material == 4;
#endif
	// water, dirt and road with their own picture also end raggedly over the tileset's ground
	bool pictured = u_groundArt > 0.5 && u_texture.x > 0.0 && (material == 3 || material == 5 || material == 6);
	if (cover < thresholdSample - 0.03 - (leafy || pictured ? ForestReach : 0.0))
	{
		gl_FragColor = vec4(0.0);
		return;
	}
	float depth = cover - u_params0.z;
	float edge = clamp(1.0 - depth / 0.35, 0.0, 1.0);
	vec2 tile = screen / u_params0.y * u_patternScale;
#ifndef CANOPY
	// Tilesets with ground pictures: the floors are not cut at a cell side but dissolved into each other, the trees on top.
	if (u_groundArt > 0.5 && u_texture.x > 0.0 && isFloor(material))
	{
		float broad = noise(tile * 2.5);
		float fine = noise(tile * 9.0);
		vec3 share = floorShare.xzw;
		vec3 shifted = share + (vec3(noise(tile * 3.0 + vec2(5.0, 1.0)), noise(tile * 3.0 + vec2(9.0, 7.0)), noise(tile * 3.0 + vec2(2.0, 13.0))) - 0.5) * 0.45 + (fine - 0.5) * 0.12;
		shifted *= step(vec3(0.001), share);
		float top = max(shifted.x, max(shifted.y, shifted.z));
		vec3 blend = clamp((shifted - (top - 0.3)) / 0.3, 0.0, 1.0) * step(vec3(0.001), share);
		float total = blend.x + blend.y + blend.z;
		vec3 ground = vec3(0.0);
		float groundAlpha = 0.0;
		if (total > 0.0)
		{
			ground = (withTexture(vec3(0.0), 0.0, tile.x, tile.y) * blend.x + withTexture(vec3(0.0), 2.0, tile.x, tile.y) * blend.y
				+ withTexture(vec3(0.0), 3.0, tile.x, tile.y) * blend.z) / total;
			groundAlpha = smoothstep(0.38, 0.52, share.x + share.y + share.z + floorShare.y + (broad - 0.5) * 0.3 + (fine - 0.5) * 0.12)
				* smoothstep(0.0, 0.2, share.x + share.y + share.z);
		}
		float treeAlpha = 0.0;
		vec3 trees = vec3(0.0);
		if (floorShare.y > 0.0)
		{
			float rim = floorShare.y + (noise(tile * 3.0) - 0.5) * 0.35 + (fine - 0.5) * 0.2;
			treeAlpha = smoothstep(0.2, 0.6, rim) * forestAlpha(tile.x, tile.y);
			trees = withTexture(vec3(0.0), 1.0, tile.x, tile.y);
		}
		if (u_floorLight.z > 0.0 && total > 0.0)
		{
			// the painted floors take the same bump as the others, from the brightness of the dominant picture
			float slot = blend.x >= max(blend.y, blend.z) ? 0.0 : (blend.y >= blend.z ? 2.0 : 3.0);
			vec2 slope = u_edge.xy * (1.5 / TU);
			float away = dot(withTexture(vec3(0.0), slot, tile.x - slope.x, tile.y - slope.y), vec3(0.299, 0.587, 0.114));
			float toward = dot(withTexture(vec3(0.0), slot, tile.x + slope.x, tile.y + slope.y), vec3(0.299, 0.587, 0.114));
			ground *= clamp(1.0 + (away - toward) / 255.0 * u_floorLight.z, 0.0, 2.0);
		}
		float alpha = treeAlpha + groundAlpha * (1.0 - treeAlpha);
		vec3 mixedColor = (trees * treeAlpha + ground * groundAlpha * (1.0 - treeAlpha)) / max(alpha, 0.001);
		gl_FragColor = vec4(clamp(mixedColor, 0.0, 255.0) / 255.0, alpha);
		return;
	}
#endif
	if (!isFloor(material) && u_params2.x > 0.0)
	{
		tile.y = (tile.y + u_params2.x * u_patternScale / TU) / u_view.x;
	}
#ifdef CANOPY
	if (material != 4)
	{
		gl_FragColor = vec4(0.0);
		return;
	}
	vec4 net = canopyTexel(tile);
	vec3 color = net.rgb * 255.0;
#else
	vec3 color = fillMaterial(material, tile.x, tile.y, edge);
#endif
	bool floorTile = isFloor(material);
#ifdef CANOPY
	bool ownLook = true;
#else
	bool ownLook = (material == 4 && u_texture.x > 0.0) || pictured;
#endif
	vec3 surfaceLight = floorTile ? u_floorLight.xyz : vec3(u_params1.w, u_edge.z, u_edge.w);
	float side = floorTile ? -1.0 : facePosition(screen);
#ifndef CANOPY
	if (side >= 0.06 || (material == 2 && side >= 0.0))
	{
		// The side continues the top over the edge on the same columns; below is how far under the edge it is.
		float onScreen = side * u_params2.x * u_patternScale;
		float below = onScreen / u_view.y; // height on the wall, in texture units
		float lip = tile.y * TU - onScreen / u_view.x;
		g_onFace = 1.0;
		g_below = below;
		g_lip = lip;
		float course = material == 1 ? (floor((lip + 8.0) / 16.0) - 1.0) * 16.0 + below : tile.y * TU;
		color = fillMaterial(material, tile.x, course / TU, edge);
		g_onFace = 0.0;
	}
	else if (material == 2 && side < 0.0 && u_params2.x > 0.0
		&& coverage(vec2(screen.x, screen.y + (u_params2.x + 8.0 * u_view.x / u_patternScale) / TU * u_params0.y), roundness) < u_params0.z)
	{
		g_nearLip = 1.0;
		color = fillMaterial(material, tile.x, tile.y, edge);
		g_nearLip = 0.0;
	}
#endif
	if (side >= 0.0)
	{
		color *= faceShade(material == 2 ? max(side, 0.06) : side);
	}
	else if (!floorTile)
	{
		color *= 1.1; // the top catches more light than the side
	}
	if (!leafy && !pictured)
	{
		color *= edgeLightShade(p, surfaceLight.x, surfaceLight.y);
	}
#ifndef CANOPY
	if (surfaceLight.z > 0.0 && side < 0.0)
	{
		vec2 slope = u_edge.xy * (1.5 / TU);
		float away = dot(fillMaterial(material, tile.x - slope.x, tile.y - slope.y, edge), vec3(0.299, 0.587, 0.114));
		float toward = dot(fillMaterial(material, tile.x + slope.x, tile.y + slope.y, edge), vec3(0.299, 0.587, 0.114));
		color *= clamp(1.0 + (away - toward) / 255.0 * surfaceLight.z, 0.0, 2.0);
	}
#endif
	if (!leafy && !pictured)
	{
		color *= 1.0 - 0.18 + 0.18 * clamp(depth / 0.1, 0.0, 1.0);
	}
	if (floorTile && !ownLook)
	{
		int slot = material - 3;
		vec3 seasonMul = u_seasonMul0;
		vec4 seasonMix = u_seasonMix0;
		if (slot == 1) { seasonMul = u_seasonMul1; seasonMix = u_seasonMix1; }
		else if (slot == 2) { seasonMul = u_seasonMul2; seasonMix = u_seasonMix2; }
		else if (slot == 3) { seasonMul = u_seasonMul3; seasonMix = u_seasonMix3; }
		color *= seasonMul;
		float patch = seasonMix.w * (0.4 + 1.2 * noise(tile * 3.0 + vec2(17.0, 5.0)));
		color += (seasonMix.xyz * 255.0 - color) * patch;
	}
	float amount = u_params2.w;
	if (amount > 0.0 && !floorTile)
	{
		// sand (snow, ash) lies in soft drifts, wider along the edges, with a fine grain and a few loose specks around them
		float drift = noise(tile * vec2(2.0, 3.2) + vec2(3.0, 9.0)) * 0.68 + noise(tile * 7.0) * 0.24 + noise(tile * 19.0) * 0.08;
		// and it piles up at the foot of a wall: probes below tell how near that is
		float foot = 0.0;
		if (!floorTile)
		{
			// the reach wobbles and every probe fades, so the heap has no straight upper side
			float wobble = 0.7 + 0.6 * noise(tile * 4.0 + vec2(11.0, 3.0));
			for (int probe = 1; probe <= 6; ++probe)
			{
				float below = coverage(vec2(screen.x, screen.y + 0.09 * float(probe) * wobble * u_params0.y), u_params1.x);
				foot += clamp((u_params0.z + 0.2 - below) / 0.4, 0.0, 1.0) / 6.0;
			}
		}
		float level = 0.9 - amount * 0.45 - edge * 0.08 - foot * 0.34;
		float heap = smoothstep(level, level + 0.16, drift);
		float grain = hash(floor(tile * TU)) - 0.5;
		float speck = step(1.0 - amount * 0.12, hash(floor(tile * TU) + vec2(31.0, 17.0))) * smoothstep(level - 0.2, level, drift);
		color += (u_overlayColor * 255.0 * (1.0 + grain * 0.16) - color) * max(heap * 0.72, speck * 0.45);
	}
	float alpha = clamp((depth + 0.03) / 0.03, 0.0, 1.0);
	if (pictured)
	{
		float rim = smoothCover + (noise(tile * 4.0) - 0.5) * 0.3 + (noise(tile * 11.0) - 0.5) * 0.12;
		alpha = smoothstep(0.38, 0.52, rim);
	}
	if (leafy)
	{
		float ragged = (isFloor(material) ? floorShare.y : smoothCover) + (noise(tile * 3.0) - 0.5) * 0.35 + (noise(tile * 9.0) - 0.5) * 0.2;
#ifdef CANOPY
		alpha = smoothstep(0.08, 0.42, ragged);
#else
		alpha = smoothstep(0.2, 0.6, ragged);
#endif
	}
#ifdef CANOPY
	// u_walls is one texel per tile, filtered: 0.5 is the wall's edge; the noise makes the leaves end ragged inside it.
	float wall = texture2D(u_walls, v_texCoord).r + (noise(tile * 5.0) - 0.5) * 0.3;
	alpha *= net.a * (1.0 - smoothstep(0.55, 0.85, wall));
#else
	if (leafy)
	{
		alpha *= mix(1.0, forestAlpha(tile.x, tile.y), u_texture.x);
	}
#endif
#ifdef CANOPY_SHADOW
	gl_FragColor = vec4(0.0, 0.0, 0.0, alpha * u_shadow.w);
#else
	gl_FragColor = vec4(clamp(color, 0.0, 255.0) / 255.0, alpha);
#endif
}
)GLSL";

inline constexpr const char* TileMergeGlslShadowMain = R"GLSL(
void main()
{
	vec2 p = v_texCoord * u_cells;
	float roundness = u_params1.x;
	float threshold = u_params0.z;
	float soft = u_shadow.z;
	// the shadow stays off the wall itself, also off the part standing above its tile
	float own = max(coverage(p, roundness), coverage(p + vec2(0.0, u_view.z / TU * u_params0.y), roundness));
	float footprint = clamp((own - (threshold - soft)) / (2.0 * soft), 0.0, 1.0);
	float strongest = 0.0;
	for (int tap = 0; tap <= 20; ++tap)
	{
		float along = float(tap) / 20.0;
		float cover = coverage(p - u_shadow.xy * along, roundness);
		strongest = max(strongest, clamp((cover - (threshold - soft)) / (2.0 * soft), 0.0, 1.0));
	}
	gl_FragColor = vec4(0.0, 0.0, 0.0, u_shadow.w * strongest * (1.0 - footprint));
}
)GLSL";
} // namespace game::view::cocos
