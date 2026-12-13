#include "ui/Background.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <new>
#include <numeric>
#include <random>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "model/base/Log.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "view/cocos/fx/SpriteLight.h"
#include "game/ResourceManifest.h"
#include "ui/Widgets.h"
#include "templates/TContainers.h"
#include "game/level/LevelLoader.h"
#include "model/base/ResourceId.h"
#include "model/editor/LevelLegend.h"
#include "model/base/MathTypes.h"

namespace game::view::cocos
{

namespace
{
	const cocos2d::Color4F FloorA(0.13f, 0.15f, 0.12f, 1.0f);
	const cocos2d::Color4F FloorB(0.15f, 0.17f, 0.14f, 1.0f);
	constexpr unsigned FloorVariants{ 2 };
	const cocos2d::Color4F FrameColor(0.4f, 0.45f, 0.52f, 1.0f);

	FPersistentString BackgroundConfig()
	{
		static const FPersistentString Path = config_refs::ResolveId(ids::configs::Background);
		return Path;
	}

	TArray<int> GroundVariantWeights(const std::string& InTileset)
	{
		TArray<int> Read;
		const model::IConfigNode& Config{ GameContext::Get<ConfigReader>().GetConfig(BackgroundConfig()) };
		const model::IConfigNode* const PerTileset = Config.FindChild("tileset_variant_weights");
		if (PerTileset)
		{
			PerTileset->TryRead(InTileset, Read);
		}
		if (Read.IsEmpty())
		{
			Config.TryRead("ground_variant_weights", Read);
		}
		if (Read.IsEmpty())
		{
			model::Log::Error("Background: \"ground_variant_weights\" is missing in %s", std::string(BackgroundConfig().View()).c_str());
			Read.PushBack(1);
		}
		return Read;
	}

	/** The highest variant that may be turned and mirrored per tile ("rotating_variants" per tileset; 0 = never): the clear tiles, whose light is even. */
	int RotatingVariants(const std::string& InTileset)
	{
		const model::IConfigNode& Config{ GameContext::Get<ConfigReader>().GetConfig(BackgroundConfig()) };
		const model::IConfigNode* const PerTileset = Config.FindChild("rotating_variants");
		int Count{ 0 };
		if (PerTileset)
		{
			PerTileset->TryRead(InTileset, Count);
		}
		return Count;
	}

	/** Grid of the variants already placed, to keep the same tile (an object, a place) from repeating close by. */
	struct FPlacedGround
	{
		int Width{ 0 };
		TArray<int> Variants;

		bool IsNear(const int InRow, const int InColumn, const int InVariant, const int Radius) const
		{
			const int Height{ Width > 0 ? static_cast<int>(Variants.Size()) / Width : 0 };
			for (int Row = std::max(0, InRow - Radius); Row <= std::min(Height - 1, InRow + Radius); ++Row)
			{
				for (int Column = std::max(0, InColumn - Radius); Column <= std::min(Width - 1, InColumn + Radius); ++Column)
				{
					if (Variants[Row * Width + Column] == InVariant)
					{
						return true;
					}
				}
			}
			return false;
		}
	};

	int PickGroundVariant(std::mt19937& InRandom, const TArray<int>& Weights)
	{
		int Roll{ static_cast<int>(InRandom() % static_cast<unsigned>(std::max(1, std::accumulate(Weights.begin(), Weights.end(), 0)))) };
		int Variant{ 1 };
		for (int Weight : Weights)
		{
			if (Roll < Weight)
			{
				return Variant;
			}
			Roll -= Weight;
			++Variant;
		}
		return 1;
	}

	// ---- the splat ground: one picture of the whole map, a few seamless grounds mixed by smooth noise ----
	float SplatHash(const int InX, const int InY, const unsigned InSeed)
	{
		unsigned Value{ static_cast<unsigned>(InX) * 374761393u + static_cast<unsigned>(InY) * 668265263u + InSeed * 2246822519u };
		Value = (Value ^ (Value >> 13)) * 1274126177u;
		return static_cast<float>((Value ^ (Value >> 16)) & 0xFFFFu) / 65535.0f;
	}

	float SplatNoise(const float InX, const float InY, const unsigned InSeed)
	{
		const int CellX{ static_cast<int>(std::floor(InX)) };
		const int CellY{ static_cast<int>(std::floor(InY)) };
		float FractionX{ InX - static_cast<float>(CellX) };
		float FractionY{ InY - static_cast<float>(CellY) };
		FractionX = FractionX * FractionX * (3.0f - 2.0f * FractionX);
		FractionY = FractionY * FractionY * (3.0f - 2.0f * FractionY);
		const float Top{ SplatHash(CellX, CellY, InSeed) + (SplatHash(CellX + 1, CellY, InSeed) - SplatHash(CellX, CellY, InSeed)) * FractionX };
		const float Bottom{ SplatHash(CellX, CellY + 1, InSeed) + (SplatHash(CellX + 1, CellY + 1, InSeed) - SplatHash(CellX, CellY + 1, InSeed)) * FractionX };
		return Top + (Bottom - Top) * FractionY;
	}

	/** Three octaves of value noise, about 0.5 in the middle. */
	float SplatField(const float InX, const float InY, const unsigned InSeed)
	{
		return SplatNoise(InX, InY, InSeed) * 0.6f + SplatNoise(InX * 2.1f + 5.2f, InY * 2.1f + 1.3f, InSeed + 1u) * 0.28f + SplatNoise(InX * 4.3f + 9.1f, InY * 4.3f + 7.7f, InSeed + 2u) * 0.12f;
	}

	float SplatSmooth(const float InLow, const float InHigh, const float InValue)
	{
		const float T{ std::clamp((InValue - InLow) / std::max(InHigh - InLow, 0.0001f), 0.0f, 1.0f) };
		return T * T * (3.0f - 2.0f * T);
	}


	// ---- the same splat ground drawn by a fragment shader: no wait at the start of a level, sharp at any zoom ----
	// The value noise uses a float hash (GLSL ES 2.0 has no integer wrap-around), so the patches differ from the CPU picture, the look is the same.
	constexpr const char* SplatFragment = R"GLSL(
#ifdef GL_ES
precision highp float;
#endif
varying vec2 v_texCoord;
varying vec4 v_fragmentColor;
uniform sampler2D u_strip;
uniform vec4 u_map;    // columns, rows, number of pictures, pixels per tile of the relief step
uniform vec4 u_strip2; // strip width in pixels, picture size in pixels, tiles one picture covers, tiles of one patch
uniform vec4 u_look;   // sharp, detail, bump
uniform vec3 u_cover;  // share of the map that pictures 2, 3 and 4 take
uniform vec3 u_seed;   // noise seeds of pictures 2, 3 and 4
uniform vec4 u_blade; // grass blades: columns and rows per tile, lean, strength
uniform float u_bladeLength; // share of a blade cell a blade fills
uniform vec3 u_sun;    // unit direction the shadows fall (tile space), relief strength

float hash(vec2 p, float seed)
{
	return fract(sin(dot(p, vec2(127.1, 311.7)) + seed * 17.13) * 43758.5453);
}
float noise(vec2 p, float seed)
{
	vec2 cell = floor(p);
	vec2 f = p - cell;
	f = f * f * (3.0 - 2.0 * f);
	float top = mix(hash(cell, seed), hash(cell + vec2(1.0, 0.0), seed), f.x);
	float bottom = mix(hash(cell + vec2(0.0, 1.0), seed), hash(cell + vec2(1.0, 1.0), seed), f.x);
	return mix(top, bottom, f.y);
}
float field(vec2 p, float seed)
{
	return noise(p, seed) * 0.6 + noise(p * 2.1 + vec2(5.2, 1.3), seed + 1.0) * 0.28 + noise(p * 4.3 + vec2(9.1, 7.7), seed + 2.0) * 0.12;
}
vec3 texel(float index, vec2 p)
{
	p = mod(p, u_strip2.y);
	return texture2D(u_strip, vec2((p.x + index * u_strip2.y + 0.5) / u_strip2.x, (p.y + 0.5) / u_strip2.y)).rgb;
}
vec3 picture(float index, vec2 tile)
{
	vec2 uv = tile / u_strip2.z;
	uv = (uv - floor(uv)) * u_strip2.y - 0.5;
	vec2 p0 = floor(uv);
	vec2 f = uv - p0;
	vec3 upper = mix(texel(index, p0), texel(index, p0 + vec2(1.0, 0.0)), f.x);
	vec3 lower = mix(texel(index, p0 + vec2(0.0, 1.0)), texel(index, p0 + vec2(1.0, 1.0)), f.x);
	return mix(upper, lower, f.y);
}
// One grass blade per cell: it tapers to a tip, leans by a random amount that grows towards the tip and rises from the base to the tip.
float bladeHeight(vec2 tile)
{
	vec2 g = vec2(tile.x * u_blade.x, tile.y * u_blade.y);
	vec2 cell = floor(g);
	vec2 f = g - cell;
	float r1 = hash(cell, 3.0);
	float r2 = hash(cell, 5.0);
	float along = clamp((1.0 - f.y) / u_bladeLength, 0.0, 1.0);
	float center = 0.5 + (r1 - 0.5) * 0.45 + (r2 - 0.5) * u_blade.z * along;
	float halfWidth = mix(0.3, 0.05, along) * (0.7 + 0.6 * r2);
	float ridge = clamp(1.0 - abs(f.x - center) / halfWidth, 0.0, 1.0);
	return ridge * (0.3 + 0.7 * along) * step(0.25, r1) * step(1.0 - f.y, u_bladeLength);
}
float luma(vec3 c)
{
	return dot(c, vec3(0.299, 0.587, 0.114));
}
void lay(float index, float cover, float seed, vec2 tile, inout vec3 color, inout float brightness)
{
	if (cover <= 0.0 || index >= u_map.z)
	{
		return;
	}
	vec3 other = picture(index, tile);
	float otherBrightness = luma(other);
	float threshold = 0.5 - (cover - 0.5) * 0.4;
	float value = field(tile / u_strip2.w + vec2(31.0 * index, 17.0 * index), seed) + (otherBrightness - brightness) * u_look.y * 0.5;
	float t = clamp((value - (threshold - u_look.x)) / max(2.0 * u_look.x, 0.0001), 0.0, 1.0);
	float mixed = t * t * (3.0 - 2.0 * t);
	color += (other - color) * mixed;
	brightness += (otherBrightness - brightness) * mixed;
}
vec4 ground(vec2 tile)
{
	vec3 color = picture(0.0, tile);
	float brightness = luma(color);
	lay(1.0, u_cover.x, u_seed.x, tile, color, brightness);
	lay(2.0, u_cover.y, u_seed.y, tile, color, brightness);
	lay(3.0, u_cover.z, u_seed.z, tile, color, brightness);
	return vec4(color, brightness);
}
void main()
{
	vec2 tile = vec2(v_texCoord.x * u_map.x, (1.0 - v_texCoord.y) * u_map.y);
	vec4 g = ground(tile);
	float gain = 1.0;
	if (u_look.z > 0.0)
	{
		// the brightness is the height; u_sun is the direction shadows fall (tile space, y down).
		// A slope rising along it faces the sun and is lit, the far side is darkened; a low sun relieves more.
		vec2 step = u_sun.xy * 7.0 / u_map.w;
		float lit = ground(tile + step).w - ground(tile - step).w;
		// grass: thin upright blades, a noise stretched along y and lit from the sun side (only where the ground is green)
		float grass = clamp((g.g - g.r) * 6.0, 0.0, 1.0);
		vec2 bladeStep = u_sun.xy * 0.7 / u_blade.xy;
		float blade = (bladeHeight(tile + bladeStep) - bladeHeight(tile - bladeStep)) * u_blade.w;
		gain = clamp(1.0 + lit * u_look.z * 3.0 * u_sun.z + blade * grass * u_look.z * u_sun.z, 0.5, 1.7);
	}
	if (u_look.w > 0.5)
	{
		gl_FragColor = vec4(vec3(clamp((gain - 1.0) * 0.8 + 0.5, 0.0, 1.0)), 1.0);
		return;
	}
	gl_FragColor = vec4(clamp(g.rgb * gain, 0.0, 1.0), 1.0) * v_fragmentColor;
}
)GLSL";

	cocos2d::Sprite* CreateSplatSpriteGpu(const unsigned InSeed, const int InColumns, const int InRows, const model::TileMergeSettings::SplatLook& InSplat)
	{
		const std::string FullPath{ cocos2d::FileUtils::getInstance()->fullPathForFilename(InSplat.Texture) };
		if (FullPath.empty() || InColumns <= 0 || InRows <= 0)
		{
			return nullptr;
		}
		cocos2d::Texture2D* const Strip = cocos2d::Director::getInstance()->getTextureCache()->addImage(FullPath);
		if (!Strip || Strip->getPixelsHigh() <= 0)
		{
			return nullptr;
		}
		const int Size{ Strip->getPixelsHigh() };
		const int Count{ std::min(InSplat.Count, Strip->getPixelsWide() / Size) };
		if (Count < 2)
		{
			return nullptr;
		}
		Strip->setTexParameters({ GL_NEAREST, GL_NEAREST, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE });
		static cocos2d::GLProgram* Program{ nullptr };
		if (!Program)
		{
			Program = cocos2d::GLProgram::createWithByteArrays(cocos2d::ccPositionTextureColor_noMVP_vert, SplatFragment);
			if (!Program)
			{
				return nullptr;
			}
			GLint Linked{ GL_FALSE };
			glGetProgramiv(Program->getProgram(), GL_LINK_STATUS, &Linked);
			if (Linked != GL_TRUE)
			{
				cocos2d::log("SPLAT shader failed: %s | %s", Program->getFragmentShaderLog().c_str(), Program->getProgramLog().c_str());
				Program->release();
				Program = nullptr;
				return nullptr;
			}
			Program->retain();
		}
		cocos2d::GLProgramState* const State = cocos2d::GLProgramState::create(Program);
		const int PixelsPerTile{ std::max(8, std::min({ 64, 4096 / InColumns, 4096 / InRows })) };
		State->setUniformTexture("u_strip", Strip);
		State->setUniformVec4("u_map", cocos2d::Vec4(static_cast<float>(InColumns), static_cast<float>(InRows), static_cast<float>(Count), static_cast<float>(PixelsPerTile)));
		State->setUniformVec4("u_strip2", cocos2d::Vec4(static_cast<float>(Strip->getPixelsWide()), static_cast<float>(Size), InSplat.TextureTiles, InSplat.PatchTiles));
		State->setUniformVec4("u_look", cocos2d::Vec4(InSplat.Sharp, InSplat.Detail, InSplat.Bump, std::getenv("TANKS_SPLAT_BUMP_DEBUG") ? 1.0f : 0.0f));
		State->setUniformVec3("u_cover", cocos2d::Vec3(InSplat.Coverage[0], InSplat.Coverage[1], InSplat.Coverage[2]));
		const auto SeedOf = [InSeed](const unsigned InLayer)
		{ return static_cast<float>((InSeed * 7u + InLayer) % 1009u); };
		State->setUniformVec4("u_blade", cocos2d::Vec4(InSplat.BladeColumns, InSplat.BladeRows, InSplat.BladeLean, InSplat.BladeStrength));
		State->setUniformFloat("u_bladeLength", InSplat.BladeLength);
		State->setUniformVec3("u_seed", cocos2d::Vec3(SeedOf(1), SeedOf(2), SeedOf(3)));
		// relief follows the current sun: shadows fall along Fall, so slopes rising along it are lit
		const model::Vec2f Fall{ GameContext::Get<DepthLook>().GetSettings().GetScreenShadow(1.0f) };
		const float FallLength{ std::sqrt(Fall.X * Fall.X + Fall.Y * Fall.Y) };
		const cocos2d::Vec3 Sun{ FallLength > 0.001f ? cocos2d::Vec3(Fall.X / FallLength, -Fall.Y / FallLength, std::clamp(FallLength, 0.4f, 1.6f)) : cocos2d::Vec3(1.0f, -1.0f, 1.0f) * 0.7071f };
		State->setUniformVec3("u_sun", Sun);
		cocos2d::Sprite* const Splat = cocos2d::Sprite::createWithTexture(Strip);
		if (!Splat)
		{
			return nullptr;
		}
		Splat->setGLProgramState(State);
		Splat->setAnchorPoint(cocos2d::Vec2::ZERO);
		Splat->setPosition(cocos2d::Vec2::ZERO);
		Splat->setBlendFunc(cocos2d::BlendFunc::DISABLE);
		Splat->setScale(static_cast<float>(InColumns) * TileSize / Splat->getContentSize().width, static_cast<float>(InRows) * TileSize / Splat->getContentSize().height);
		const model::Color Grade{ GameContext::Get<DepthLook>().GetSettings().GetWorldGrade() };
		Splat->setColor(cocos2d::Color3B(static_cast<GLubyte>(std::clamp<int>(Grade.R, 0, 255)), static_cast<GLubyte>(std::clamp<int>(Grade.G, 0, 255)), static_cast<GLubyte>(std::clamp<int>(Grade.B, 0, 255))));
		return Splat;
	}

	cocos2d::Sprite* CreateSplatSprite(const unsigned InSeed, const int InColumns, const int InRows, const model::TileMergeSettings::SplatLook& InSplat)
	{
		cocos2d::Image Strip;
		const std::string FullPath{ cocos2d::FileUtils::getInstance()->fullPathForFilename(InSplat.Texture) };
		if (FullPath.empty() || !Strip.initWithImageFile(FullPath))
		{
			return nullptr;
		}
		const int Size{ Strip.getHeight() };
		const int Count{ std::min(InSplat.Count, Strip.getWidth() / std::max(Size, 1)) };
		const size_t Stride{ static_cast<size_t>(Strip.getRenderFormat() == cocos2d::Texture2D::PixelFormat::RGBA8888 ? 4 : (Strip.getRenderFormat() == cocos2d::Texture2D::PixelFormat::RGB888 ? 3 : 0)) };
		if (Size <= 0 || Count < 2 || Stride == 0 || InColumns <= 0 || InRows <= 0)
		{
			return nullptr;
		}
		const unsigned char* const Source = Strip.getData();
		const int StripWidth{ Strip.getWidth() };
		const int PixelsPerTile{ std::max(8, std::min({ 64, 4096 / InColumns, 4096 / InRows })) };
		const int Width{ InColumns * PixelsPerTile };
		const int Height{ InRows * PixelsPerTile };

		// bilinear read of picture `InIndex` at the world position (in tiles)
		const auto Sample = [&](const int InIndex, const float InTileX, const float InTileY, float* const OutColor)
		{
			float U = InTileX / InSplat.TextureTiles;
			float V{ InTileY / InSplat.TextureTiles };
			U = (U - std::floor(U)) * static_cast<float>(Size) - 0.5f;
			V = (V - std::floor(V)) * static_cast<float>(Size) - 0.5f;
			const int X0{ static_cast<int>(std::floor(U)) };
			const int Y0{ static_cast<int>(std::floor(V)) };
			const float FractionX{ U - static_cast<float>(X0) };
			const float FractionY{ V - static_cast<float>(Y0) };
			for (int Channel = 0; Channel < 3; ++Channel)
			{
				float Value[2][2];
				for (int OffsetY = 0; OffsetY < 2; ++OffsetY)
				{
					for (int OffsetX = 0; OffsetX < 2; ++OffsetX)
					{
						const int X{ ((X0 + OffsetX) % Size + Size) % Size + InIndex * Size };
						const int Y{ ((Y0 + OffsetY) % Size + Size) % Size };
						Value[OffsetY][OffsetX] = static_cast<float>(Source[(static_cast<size_t>(Y) * static_cast<size_t>(StripWidth) + static_cast<size_t>(X)) * Stride + static_cast<size_t>(Channel)]);
					}
				}
				const float Upper{ Value[0][0] + (Value[0][1] - Value[0][0]) * FractionX };
				const float Lower{ Value[1][0] + (Value[1][1] - Value[1][0]) * FractionX };
				OutColor[Channel] = Upper + (Lower - Upper) * FractionY;
			}
		};

		TArray<unsigned char> Pixels;
		Pixels.Resize(static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4, 255);
		TArray<float> Height2D;
		Height2D.Resize(static_cast<size_t>(Width) * static_cast<size_t>(Height), 0.0f);
		const float PatchScale{ 1.0f / InSplat.PatchTiles };
		for (int Y = 0; Y < Height; ++Y)
		{
			// the picture's first row is the top of the map
			const float TileY{ static_cast<float>(InRows) - (static_cast<float>(Y) + 0.5f) / static_cast<float>(PixelsPerTile) };
			for (int X = 0; X < Width; ++X)
			{
				const float TileX{ (static_cast<float>(X) + 0.5f) / static_cast<float>(PixelsPerTile) };
				float Color[3];
				Sample(0, TileX, TileY, Color);
				float Brightness{ (Color[0] * 0.299f + Color[1] * 0.587f + Color[2] * 0.114f) / 255.0f };
				for (int Layer = 1; Layer < Count; ++Layer)
				{
					const float Coverage{ InSplat.Coverage[Layer - 1] };
					if (Coverage <= 0.0f)
					{
						continue;
					}
					float Other[3];
					Sample(Layer, TileX, TileY, Other);
					const float OtherBrightness{ (Other[0] * 0.299f + Other[1] * 0.587f + Other[2] * 0.114f) / 255.0f };
					const float Threshold{ 0.5f - (Coverage - 0.5f) * 0.4f };
					const float Field{ SplatField(TileX * PatchScale + 31.0f * static_cast<float>(Layer), TileY * PatchScale + 17.0f * static_cast<float>(Layer), InSeed * 7u + static_cast<unsigned>(Layer)) };
					const float Mix{ SplatSmooth(Threshold - InSplat.Sharp, Threshold + InSplat.Sharp, Field + (OtherBrightness - Brightness) * InSplat.Detail * 0.5f) };
					for (int Channel = 0; Channel < 3; ++Channel)
					{
						Color[Channel] += (Other[Channel] - Color[Channel]) * Mix;
					}
					Brightness += (OtherBrightness - Brightness) * Mix;
				}
				unsigned char* const Out = &Pixels[(static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4];
				for (int Channel = 0; Channel < 3; ++Channel)
				{
					Out[Channel] = static_cast<unsigned char>(std::clamp(Color[Channel], 0.0f, 255.0f));
				}
				Height2D[static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)] = Brightness;
			}
		}
		if (InSplat.Bump > 0.0f)
		{
			// relief: the brightness of the ground is its height; a slope facing the sun (up-left on screen) is lit, the far side darkened
			const auto HeightAt = [&](const int InX, const int InY)
			{ return Height2D[static_cast<size_t>(std::clamp(InY, 0, Height - 1)) * static_cast<size_t>(Width) + static_cast<size_t>(std::clamp(InX, 0, Width - 1))]; };
			for (int Y = 0; Y < Height; ++Y)
			{
				for (int X = 0; X < Width; ++X)
				{
					const float Lit{ HeightAt(X + 1, Y + 1) - HeightAt(X - 1, Y - 1) };
					const float Gain{ std::clamp(1.0f + Lit * InSplat.Bump * 2.5f, 0.6f, 1.5f) };
					unsigned char* const Out = &Pixels[(static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4];
					for (int Channel = 0; Channel < 3; ++Channel)
					{
						Out[Channel] = static_cast<unsigned char>(std::clamp(static_cast<float>(Out[Channel]) * Gain, 0.0f, 255.0f));
					}
				}
			}
		}
		auto Texture{ new (std::nothrow) cocos2d::Texture2D() };
		if (!Texture || !Texture->initWithData(Pixels.GetData(), static_cast<ssize_t>(Pixels.Size()), cocos2d::Texture2D::PixelFormat::RGBA8888, Width, Height, cocos2d::Size(static_cast<float>(Width), static_cast<float>(Height))))
		{
			delete Texture;
			return nullptr;
		}
		Texture->autorelease();
		cocos2d::Sprite* const Splat = cocos2d::Sprite::createWithTexture(Texture);
		if (!Splat)
		{
			return nullptr;
		}
		Splat->setAnchorPoint(cocos2d::Vec2::ZERO);
		Splat->setPosition(cocos2d::Vec2::ZERO);
		// the engine divides the pixels by its content scale (HD resources): size by what the sprite reports
		Splat->setScale(static_cast<float>(InColumns) * TileSize / Splat->getContentSize().width);
		// the world grade of the light (the lit shader of the tiles needs normal maps and shows this picture black)
		const model::Color Grade{ GameContext::Get<DepthLook>().GetSettings().GetWorldGrade() };
		Splat->setColor(cocos2d::Color3B(static_cast<GLubyte>(std::clamp<int>(Grade.R, 0, 255)), static_cast<GLubyte>(std::clamp<int>(Grade.G, 0, 255)), static_cast<GLubyte>(std::clamp<int>(Grade.B, 0, 255))));
		return Splat;
	}

	cocos2d::Node* CreateGroundTile(const std::string& InTileset, const int InRow, const int InColumn, const int InSubdivision, const int InSubRow, const int InSubColumn, std::mt19937& InRandom, const TArray<int>& InWeights, FPlacedGround& InPlaced, const int InRotating, const model::GroundEntry* const InGround, const bool bInMergedFloor, const std::string_view InCovered)
	{
		const bool bIsMerged{ InGround && !InGround->Merge.empty() && (bInMergedFloor || InCovered.find(InGround->Merge) != std::string_view::npos) };
		const bool bHasFloorFrame{ InGround && !InGround->Frame.empty() && !bIsMerged };
		int GroundVariant{ 0 };
		if (!bHasFloorFrame)
		{
			const int GridRow{ InRow * InSubdivision + InSubRow };
			const int GridColumn{ InColumn * InSubdivision + InSubColumn };
			constexpr int Attempts{ 8 };
			for (int Attempt = 0; Attempt < Attempts; ++Attempt)
			{
				GroundVariant = PickGroundVariant(InRandom, InWeights);
				// Common tiles only avoid their direct neighbours; rare ones (objects, places) keep a few tiles apart.
				const bool bRare{ GroundVariant <= static_cast<int>(InWeights.Size()) && InWeights[GroundVariant - 1] < 3 };
				if (!InPlaced.IsNear(GridRow, GridColumn, GroundVariant, bRare ? 3 : 1))
				{
					break;
				}
			}
			InPlaced.Variants[GridRow * InPlaced.Width + GridColumn] = GroundVariant;
		}
		const std::string CurrentFrame{ bHasFloorFrame ? InGround->Frame + "_" + std::to_string(1 + static_cast<int>(InRandom() % FloorVariants))
													   : "ground_" + std::to_string(GroundVariant) };
		auto CurrentSprite{ widgets::CreateFrameSprite(ResourceManifest::GetTilesetFrame(InTileset, CurrentFrame)) };
		if (!CurrentSprite)
		{
			auto Plain{ cocos2d::DrawNode::create() };
			Plain->drawSolidRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(TileSize, TileSize), (InRow + InColumn) % 2 ? FloorA : FloorB);
			Plain->setPosition(InColumn * TileSize, InRow * TileSize);
			return Plain;
		}
		if (GroundVariant > 0 && GroundVariant <= InRotating)
		{
			CurrentSprite->setRotation(90.0f * static_cast<float>(InRandom() % 4));
			CurrentSprite->setFlippedX((InRandom() & 1u) != 0);
		}
		CurrentSprite->setScale((TileSize / InSubdivision) / CurrentSprite->getContentSize().width);
		if (InGround && !bHasFloorFrame && !bIsMerged)
		{
			CurrentSprite->setColor(cocos2d::Color3B(InGround->Tint.R, InGround->Tint.G, InGround->Tint.B));
		}
		CurrentSprite->setPosition((InColumn + (InSubColumn + 0.5f) / InSubdivision) * TileSize, (InRow + (InSubRow + 0.5f) / InSubdivision) * TileSize);
		GameContext::Get<SpriteLight>().Apply(*CurrentSprite, 0.0f, model::LitClass::Floor);
		return CurrentSprite;
	}
}

cocos2d::Node* CreateBackground(const unsigned InSeed, const std::string& InTileset, const int InColumns, const int InRows, const TArray<std::string>& InGround, const model::LevelLegend& InLegend, const bool bInMergedFloor, const std::string_view InCovered, const model::TileMergeSettings::SplatLook* const InSplat)
{
	auto CurrentRoot{ cocos2d::Node::create() };
	std::mt19937 Random(InSeed);
	const TArray<int> Weights{ GroundVariantWeights(InTileset) };
	const int Subdivision{ GameContext::Get<DepthLook>().GetSettings().GetGroundSubdivision() };
	const int Rotating{ RotatingVariants(InTileset) };
	FPlacedGround Placed;
	Placed.Width = InColumns * Subdivision;
	Placed.Variants.Resize(static_cast<size_t>(Placed.Width) * static_cast<size_t>(InRows * Subdivision), 0);

	bool bSplat{ false };
	if (InSplat && InSplat->IsEnabled())
	{
		// the shader draws the ground; the picture mixed on the processor stays as the fallback (and with TANKS_SPLAT_CPU set)
		cocos2d::Sprite* Splat{ std::getenv("TANKS_SPLAT_CPU") ? nullptr : CreateSplatSpriteGpu(InSeed, InColumns, InRows, *InSplat) };
		if (!Splat)
		{
			Splat = CreateSplatSprite(InSeed, InColumns, InRows, *InSplat);
		}
		if (Splat)
		{
			CurrentRoot->addChild(Splat);
			bSplat = true;
		}
	}

	for (int Row = 0; Row < InRows; ++Row)
	{
		for (int Column = 0; Column < InColumns; ++Column)
		{
			const int TopRow{ InRows - 1 - Row };
			const model::GroundEntry* Ground{ nullptr };
			if (TopRow < static_cast<int>(InGround.Size()) && Column < static_cast<int>(InGround[TopRow].size()))
			{
				Ground = InLegend.FindGround(InGround[TopRow][Column]);
			}
			for (int SubRow = 0; SubRow < Subdivision; ++SubRow)
			{
				for (int SubColumn = 0; SubColumn < Subdivision; ++SubColumn)
				{
					// the splat picture is the ground; only cells with their own floor frame still get a tile
					if (bSplat && !(Ground && !Ground->Frame.empty() && !(Ground->Merge.empty() ? false : (bInMergedFloor || InCovered.find(Ground->Merge) != std::string_view::npos))))
					{
						continue;
					}
					CurrentRoot->addChild(CreateGroundTile(InTileset, Row, Column, Subdivision, SubRow, SubColumn, Random, Weights, Placed, Rotating, Ground, bInMergedFloor, InCovered));
				}
			}
		}
	}

	auto CurrentFrame{ cocos2d::DrawNode::create() };
	CurrentFrame->drawRect(cocos2d::Vec2(1, 1), cocos2d::Vec2(InColumns * TileSize - 1, InRows * TileSize - 1), FrameColor);
	CurrentRoot->addChild(CurrentFrame, 1);
	return CurrentRoot;
}

} // namespace game::view::cocos
