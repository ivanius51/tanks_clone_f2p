#pragma once

#include "ui/TileMergeMaterialShaders.h"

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
// surface detail of the walls, grey 128 = no change: r brick clay, g concrete, b wood grain; u_wallDetailMix 0 = off
uniform sampler2D u_wallDetail;
uniform float u_wallDetailMix;
// 4x4 tile shape masks, 0..1 like the noise they replace: r where plaster stays on bricks, g where concrete breaks;
// u_wallMasksOn 0 = the noise
uniform sampler2D u_wallMasks;
uniform float u_wallMasksOn;
// top squash, front squash, rise of the walls above their tiles in texture units, brick rows across a one-tile top
uniform vec4 u_view;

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
		// A shore at the rim of water, mud and road: a band of sand, wet soil or dust in the colour of the neighbouring ground, so the
		// floor does not end in a hard cut but wears off over a short stretch (the band is ragged by the same noise).
		float shore = smoothstep(0.42, 0.98, edge + (broad - 0.5) * 0.35 + (fine - 0.5) * 0.2) * (1.0 - treeAlpha);
		vec3 shoreColor = material == 3 ? vec3(198.0, 178.0, 128.0) : (material == 5 ? vec3(70.0, 52.0, 36.0) : vec3(176.0, 160.0, 134.0));
		float shoreAmount = material == 3 ? 0.5 : (material == 5 ? 0.4 : 0.3);
		mixedColor = mix(mixedColor, shoreColor * (0.75 + 0.5 * fine), shore * shoreAmount);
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
