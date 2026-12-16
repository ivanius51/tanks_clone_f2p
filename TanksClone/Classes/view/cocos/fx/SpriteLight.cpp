#include "view/cocos/fx/SpriteLight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>

#include "cocos2d.h"

#include "core/GameContext.h"
#include "services/DepthLook.h"

namespace game
{
namespace
{
	constexpr float FullTurnDeg{ 360.0f };
	constexpr float ColorScale{ 1.0f / 255.0f };
	constexpr std::size_t MaxCachedStates{ 512 };
	constexpr float DegToRad{ 3.14159265f / 180.0f };
	constexpr std::string_view ColorSuffix{ ".png" };
	constexpr std::string_view NormalSuffix{ "_n.png" };

	const char* const LitVertex = R"(
attribute vec4 a_position;
attribute vec2 a_texCoord;
attribute vec4 a_color;
#ifdef GL_ES
varying lowp vec4 v_fragmentColor;
varying mediump vec2 v_texCoord;
varying mediump vec2 v_worldPos;
#else
varying vec4 v_fragmentColor;
varying vec2 v_texCoord;
varying vec2 v_worldPos;
#endif
void main()
{
	gl_Position = CC_PMatrix * a_position;
	v_fragmentColor = a_color;
	v_texCoord = a_texCoord;
	v_worldPos = a_position.xy;
}
)";

	const char* const LitFragment = R"(
#ifdef GL_ES
precision mediump float;
#endif
varying vec4 v_fragmentColor;
varying vec2 v_texCoord;
varying vec2 v_worldPos;
uniform vec4 u_flashes[4];
uniform vec3 u_flashColors[4];
uniform vec2 u_lightStep;
uniform vec3 u_ambient;
uniform vec4 u_highlight;
uniform vec2 u_edge;
uniform sampler2D u_normals;
uniform vec3 u_light;
uniform vec3 u_normalMode;
uniform float u_flashOn;
uniform vec4 u_recolor;
const vec3 Luma = vec3(0.299, 0.587, 0.114);
void main()
{
	vec4 Texel = texture2D(CC_Texture0, v_texCoord);
	if (u_recolor.w > 0.5)
	{
		// the texture is premultiplied; masks are tuned on straight colour, so soft edges are not left unpainted
		vec3 Straight = Texel.rgb / max(Texel.a, 0.0001);
		float Light = dot(Straight, Luma);
		// green paint (the pixel-art tanks) and every grey but the black outline (the white-base tanks: the dark barrel seams too); the yellow stripe stays
		float Mask = smoothstep(0.03, 0.14, Straight.g - max(Straight.r, Straight.b));
		float Grey = (1.0 - smoothstep(0.05, 0.16, max(Straight.r, max(Straight.g, Straight.b)) - min(Straight.r, min(Straight.g, Straight.b)))) * smoothstep(0.1, 0.22, Light);
		vec3 Painted = clamp(u_recolor.rgb * (Light / mix(0.8, 0.42, Mask)), 0.0, 1.0);
		Texel.rgb = mix(Texel.rgb, Painted * Texel.a, max(Mask, Grey));
	}
	vec4 Toward = texture2D(CC_Texture0, v_texCoord + u_lightStep);
	vec4 Away = texture2D(CC_Texture0, v_texCoord - u_lightStep);
	float Rim = clamp(Texel.a - Toward.a, 0.0, 1.0);
	float Dark = clamp(Texel.a - Away.a, 0.0, 1.0);
	float Bump = dot(Away.rgb - Toward.rgb, Luma) * Toward.a * Away.a;
	vec3 Lit = mix(Texel.rgb * u_ambient, u_highlight.rgb * Texel.a, Rim * u_highlight.a);
	float Shaping = 1.0 - Dark * u_edge.x;
	vec3 SurfaceNormal = vec3(0.0, 0.0, 1.0);
	if (u_normalMode.z > 0.5)
	{
		SurfaceNormal = texture2D(u_normals, v_texCoord).rgb * 2.0 - 1.0;
		Shaping += (dot(SurfaceNormal, u_light) - u_light.z) * u_edge.y;
	}
	else
	{
		Shaping += Bump * u_edge.y;
	}
	Lit *= clamp(Shaping, 0.0, 2.0);
	vec3 Glow = vec3(0.0);
	for (int Index = 0; Index < 4; ++Index)
	{
		vec4 Flash = u_flashes[Index];
		float Fall = clamp(1.0 - distance(v_worldPos, Flash.xy) / max(Flash.z, 1.0), 0.0, 1.0);
		float Relief = 1.0;
		if (u_normalMode.x > 0.5 && u_normalMode.z > 0.5)
		{
			// The ground is never turned, so the way to the flash is the same in the texture, with v pointing down.
			vec2 To = Flash.xy - v_worldPos;
			vec3 Ray = normalize(vec3(To.x, -To.y, max(Flash.z, 1.0) * 0.25));
			Relief = clamp(1.0 + (dot(SurfaceNormal, Ray) - Ray.z) * 2.0, 0.0, 2.5);
		}
		Glow += u_flashColors[Index] * (Fall * Fall * Flash.w * Relief);
	}
	Lit += Texel.rgb * Glow * u_flashOn;
	gl_FragColor = v_fragmentColor * vec4(Lit, Texel.a);
}
)";

	const char* const RecolorFragment = R"(
#ifdef GL_ES
precision mediump float;
#endif
varying vec4 v_fragmentColor;
varying vec2 v_texCoord;
uniform vec4 u_recolor;
const vec3 Luma = vec3(0.299, 0.587, 0.114);
void main()
{
	vec4 Texel = texture2D(CC_Texture0, v_texCoord);
	vec3 Straight = Texel.rgb / max(Texel.a, 0.0001);
	float Light = dot(Straight, Luma);
	float Mask = smoothstep(0.03, 0.14, Straight.g - max(Straight.r, Straight.b));
	float Grey = (1.0 - smoothstep(0.05, 0.16, max(Straight.r, max(Straight.g, Straight.b)) - min(Straight.r, min(Straight.g, Straight.b)))) * smoothstep(0.1, 0.22, Light);
	vec3 Painted = clamp(u_recolor.rgb * (Light / mix(0.8, 0.42, Mask)), 0.0, 1.0);
	Texel.rgb = mix(Texel.rgb, Painted * Texel.a, max(Mask, Grey));
	gl_FragColor = v_fragmentColor * vec4(Texel.rgb, Texel.a);
}
)";

	const char* const RutFragment = R"(
#ifdef GL_ES
precision mediump float;
#endif
varying vec4 v_fragmentColor;
varying vec2 v_texCoord;
const float CoreDark = 0.65;
const float LitSlope = 0.85;
const float ShadedSlope = 0.9;
void main()
{
	vec4 Groove = texture2D(CC_Texture0, v_texCoord);
	float Slope = Groove.r * 2.0 - 1.0;
	float Shade = Slope * (v_fragmentColor.r * 2.0 - 1.0);
	float Strength = v_fragmentColor.g;
	float Lit = max(Shade, 0.0) * LitSlope;
	float Dark = Groove.a * CoreDark + max(-Shade, 0.0) * ShadedSlope;
	vec4 Result = Lit > Dark ? vec4(1.0, 1.0, 1.0, Lit - Dark) : vec4(0.0, 0.0, 0.0, Dark - Lit);
	gl_FragColor = vec4(Result.rgb, Result.a * Strength * v_fragmentColor.a);
}
)";

	constexpr int RutTextureWidth{ 64 };
	constexpr int RutTextureHeight{ 4 };
	constexpr float RutCenterLeft{ 0.1f };
	constexpr float RutCenterRight{ 0.9f };
	constexpr float RutHalfWidth{ 0.12f };
	constexpr float Pi{ 3.14159265f };
	constexpr float BumpToStrength{ 0.5f };
	constexpr float NeutralSlope{ 128.0f };
	constexpr float SlopeRange{ 127.0f };

	cocos2d::Vec3 ToVec3(const model::Color InColor)
	{
		return { InColor.R * ColorScale, InColor.G * ColorScale, InColor.B * ColorScale };
	}

	cocos2d::Texture2D* LoadNormalTexture(cocos2d::Texture2D& InTexture)
	{
		cocos2d::TextureCache* const Cache = cocos2d::Director::getInstance()->getTextureCache();
		std::string Path{ Cache->getTextureFilePath(&InTexture) };
		if (Path.size() <= ColorSuffix.size() || Path.compare(Path.size() - ColorSuffix.size(), ColorSuffix.size(), ColorSuffix) != 0)
		{
			return nullptr;
		}
		Path.replace(Path.size() - ColorSuffix.size(), ColorSuffix.size(), NormalSuffix);
		return cocos2d::FileUtils::getInstance()->isFileExist(Path) ? Cache->addImage(Path) : nullptr;
	}

	std::uint64_t MakeKey(const cocos2d::Texture2D& InTexture, const int InBucket, const model::LitClass InClass, const model::Color* const InRecolor)
	{
		std::uint64_t Key{ (static_cast<std::uint64_t>(InTexture.getName()) << 8) | (static_cast<std::uint64_t>(InClass) << 5) | static_cast<std::uint64_t>(InBucket) };
		if (InRecolor)
		{
			// Bit 4 is free in the low byte; the colour sits above the 32 bits of the texture name.
			Key |= (1u << 4) | (static_cast<std::uint64_t>(InRecolor->R) << 40) | (static_cast<std::uint64_t>(InRecolor->G) << 48) | (static_cast<std::uint64_t>(InRecolor->B) << 56);
		}
		return Key;
	}
}

SpriteLight::~SpriteLight()
{
	Reset();
	CC_SAFE_RELEASE(RutState);
	CC_SAFE_RELEASE(RutProgram);
	CC_SAFE_RELEASE(RutTexture);
	CC_SAFE_RELEASE(RecolorProgram);
	if (Program)
	{
		Program->release();
	}
}

bool SpriteLight::IsEnabled() const
{
	DepthLook& Depth{ GameContext::Get<DepthLook>() };
	return Depth.IsTiltEnabled() && Depth.GetSettings().IsLightShaderEnabled();
}

int SpriteLight::GetDirectionBucket(const float InRotationDeg)
{
	const float Step{ FullTurnDeg / DirectionBuckets };
	const int Bucket{ static_cast<int>(std::lround(InRotationDeg / Step)) % DirectionBuckets };
	return Bucket < 0 ? Bucket + DirectionBuckets : Bucket;
}

void SpriteLight::Apply(cocos2d::Sprite& InSprite, const float InWorldRotationDeg, const model::LitClass InClass, const model::Color* const InRecolor)
{
	cocos2d::Texture2D* const Texture = InSprite.getTexture();
	if (!Texture || !IsEnabled())
	{
		Clear(InSprite);
		return;
	}
	RefreshIfChanged();
	UpdateFlashes();
	if (cocos2d::GLProgramState* const State = FindOrMake(*Texture, GetDirectionBucket(InWorldRotationDeg), InClass, InRecolor))
	{
		InSprite.setGLProgramState(State);
	}
}

bool SpriteLight::PrepareRut()
{
	if (RutState)
	{
		return true;
	}
	RutProgram = cocos2d::GLProgram::createWithByteArrays(LitVertex, RutFragment);
	if (!RutProgram)
	{
		return false;
	}
	RutProgram->retain();
	std::array<std::uint8_t, RutTextureWidth * RutTextureHeight * 4> Pixels{};
	for (int Column = 0; Column < RutTextureWidth; ++Column)
	{
		const float Across{ static_cast<float>(Column) / static_cast<float>(RutTextureWidth - 1) };
		float Slope{ 0.0f };
		float Depth{ 0.0f };
		for (const float Center : { RutCenterLeft, RutCenterRight })
		{
			const float Offset{ (Across - Center) / RutHalfWidth };
			if (std::fabs(Offset) < 1.0f)
			{
				Slope = -std::sin(Pi * Offset);
				Depth = 0.5f + 0.5f * std::cos(Pi * Offset);
			}
		}
		for (int Row = 0; Row < RutTextureHeight; ++Row)
		{
			std::uint8_t* const Pixel = &Pixels[static_cast<size_t>(Row * RutTextureWidth + Column) * 4];
			Pixel[0] = static_cast<std::uint8_t>(NeutralSlope + Slope * SlopeRange);
			Pixel[1] = static_cast<std::uint8_t>(NeutralSlope);
			Pixel[2] = static_cast<std::uint8_t>(NeutralSlope);
			Pixel[3] = static_cast<std::uint8_t>(Depth * 255.0f);
		}
	}
	RutTexture = new cocos2d::Texture2D();
	RutTexture->initWithData(Pixels.data(), Pixels.size(), cocos2d::Texture2D::PixelFormat::RGBA8888, RutTextureWidth, RutTextureHeight, cocos2d::Size(static_cast<float>(RutTextureWidth), static_cast<float>(RutTextureHeight)));
	RutState = cocos2d::GLProgramState::create(RutProgram);
	RutState->retain();
	return true;
}

cocos2d::Sprite* SpriteLight::CreateRut(const float InRotationDeg)
{
	if (!IsEnabled() || !PrepareRut())
	{
		return nullptr;
	}
	const model::DepthLookSettings& Settings{ GameContext::Get<DepthLook>().GetSettings() };
	if (!Settings.GetFeatures(model::LitClass::Floor).bBump)
	{
		return nullptr;
	}
	const model::SceneLight& Light{ Settings.GetLight() };
	const model::Vec2f Direction{ Light.GetTextureDirection(InRotationDeg) };
	const float Across{ Direction.X * std::cos(Light.GetElevationDeg() * DegToRad) };
	const float Strength{ std::clamp(Light.GetBumpStrength() * BumpToStrength, 0.0f, 1.0f) };
	cocos2d::Sprite* const Rut = cocos2d::Sprite::createWithTexture(RutTexture);
	Rut->setGLProgramState(RutState);
	Rut->setBlendFunc(cocos2d::BlendFunc::ALPHA_NON_PREMULTIPLIED);
	Rut->setColor(cocos2d::Color3B(static_cast<GLubyte>((Across * 0.5f + 0.5f) * 255.0f), static_cast<GLubyte>(Strength * 255.0f), 0));
	return Rut;
}

void SpriteLight::Clear(cocos2d::Sprite& InSprite)
{
	if ((!Program || InSprite.getGLProgram() != Program) && (!RecolorProgram || InSprite.getGLProgram() != RecolorProgram))
	{
		return;
	}
	InSprite.setGLProgramState(cocos2d::GLProgramState::getOrCreateWithGLProgramName(cocos2d::GLProgram::SHADER_NAME_POSITION_TEXTURE_COLOR_NO_MVP, InSprite.getTexture()));
}

cocos2d::GLProgramState* SpriteLight::FindOrMakeRecolor(const model::Color& InRecolor)
{
	const std::uint32_t Key{ (static_cast<std::uint32_t>(InRecolor.R) << 16) | (static_cast<std::uint32_t>(InRecolor.G) << 8) | InRecolor.B };
	if (cocos2d::GLProgramState* const* const Found = RecolorStates.Find(Key))
	{
		return *Found;
	}
	if (!RecolorProgram)
	{
		RecolorProgram = cocos2d::GLProgram::createWithByteArrays(LitVertex, RecolorFragment);
		if (!RecolorProgram)
		{
			return nullptr;
		}
		RecolorProgram->retain();
	}
	cocos2d::GLProgramState* const State = cocos2d::GLProgramState::create(RecolorProgram);
	if (!State)
	{
		return nullptr;
	}
	State->retain();
	State->setUniformVec4("u_recolor", cocos2d::Vec4(InRecolor.R * ColorScale, InRecolor.G * ColorScale, InRecolor.B * ColorScale, 1.0f));
	RecolorStates.InsertOrAssign(Key, State);
	return State;
}

void SpriteLight::ApplyRecolor(cocos2d::Sprite& InSprite, const model::Color* const InRecolor)
{
	if (!InRecolor)
	{
		Clear(InSprite);
		InSprite.setColor(cocos2d::Color3B::WHITE);
		return;
	}
	cocos2d::GLProgramState* const State = FindOrMakeRecolor(*InRecolor);
	if (!State)
	{
		CCLOGERROR("SpriteLight: failed to create the unlit tank recolor shader");
		return;
	}
	InSprite.setColor(cocos2d::Color3B::WHITE);
	InSprite.setGLProgramState(State);
}

cocos2d::GLProgramState* SpriteLight::FindOrMake(cocos2d::Texture2D& InTexture, const int InBucket, const model::LitClass InClass, const model::Color* const InRecolor)
{
	const std::uint64_t Key{ MakeKey(InTexture, InBucket, InClass, InRecolor) };
	if (FLitState* const Found = States.Find(Key); Found && Found->Texture == &InTexture)
	{
		return Found->State;
	}
	if (!Program)
	{
		Program = cocos2d::GLProgram::createWithByteArrays(LitVertex, LitFragment);
		if (!Program)
		{
			return nullptr;
		}
		Program->retain();
	}
	if (States.Size() >= MaxCachedStates)
	{
		Reset();
	}
	FLitState Lit;
	Lit.Texture = &InTexture;
	Lit.State = cocos2d::GLProgramState::create(Program);
	Lit.Bucket = InBucket;
	Lit.Class = InClass;
	if (InRecolor)
	{
		Lit.Recolor = cocos2d::Vec4(InRecolor->R / 255.0f, InRecolor->G / 255.0f, InRecolor->B / 255.0f, 1.0f);
	}
	InTexture.retain();
	Lit.State->retain();
	Lit.NormalTexture = LoadNormalTexture(InTexture);
	if (Lit.NormalTexture)
	{
		Lit.NormalTexture->retain();
		Lit.State->setUniformTexture("u_normals", Lit.NormalTexture);
	}
	SetUniforms(Lit);
	SetFlashUniforms(*Lit.State);
	if (FLitState* const Stale = States.Find(Key))
	{
		Stale->Texture->release();
		Stale->State->release();
		CC_SAFE_RELEASE(Stale->NormalTexture);
	}
	States.InsertOrAssign(Key, Lit);
	return Lit.State;
}

void SpriteLight::SetUniforms(const FLitState& InLit) const
{
	const model::DepthLookSettings& Settings{ GameContext::Get<DepthLook>().GetSettings() };
	const model::SceneLight& Light{ Settings.GetLight() };
	const model::Vec2f Direction{ Light.GetTextureDirection(static_cast<float>(InLit.Bucket) * FullTurnDeg / DirectionBuckets) };
	const float StepU{ Light.GetRimPx() / static_cast<float>(InLit.Texture->getPixelsWide()) };
	const float StepV{ Light.GetRimPx() / static_cast<float>(InLit.Texture->getPixelsHigh()) };
	InLit.State->setUniformVec2("u_lightStep", cocos2d::Vec2(Direction.X * StepU, Direction.Y * StepV));
	InLit.State->setUniformVec3("u_ambient", ToVec3(Settings.GetWorldGrade()));
	const model::LightFeatures Features{ Settings.GetFeatures(InLit.Class) };
	const cocos2d::Vec3 Highlight{ ToVec3(Light.GetHighlight()) };
	InLit.State->setUniformVec4("u_highlight", cocos2d::Vec4(Highlight.x, Highlight.y, Highlight.z, Features.Highlight(Light.GetHighlightStrength())));
	InLit.State->setUniformVec2("u_edge", cocos2d::Vec2(Features.DarkEdge(Light.GetEdgeDark()), Features.Bump(Light.GetBumpStrength())));
	InLit.State->setUniformFloat("u_flashOn", Features.bFlashes ? 1.0f : 0.0f);
	InLit.State->setUniformVec4("u_recolor", InLit.Recolor);
	const float Elevation{ Light.GetElevationDeg() * DegToRad };
	InLit.State->setUniformVec3("u_light", cocos2d::Vec3(Direction.X * std::cos(Elevation), Direction.Y * std::cos(Elevation), std::sin(Elevation)));
	const bool bUseNormals{ InLit.NormalTexture && (Features.bNormalMap || (InLit.Class == model::LitClass::Floor && Features.bBump && Features.bTileNormals)) };
	InLit.State->setUniformVec3("u_normalMode", cocos2d::Vec3(InLit.Class == model::LitClass::Floor ? 1.0f : 0.0f, 0.0f, bUseNormals ? 1.0f : 0.0f));
}

void SpriteLight::RefreshIfChanged()
{
	const std::uint32_t Revision{ GameContext::Get<DepthLook>().GetRevision() };
	if (Revision == SeenRevision)
	{
		return;
	}
	SeenRevision = Revision;
	for (const auto& Entry : States)
	{
		SetUniforms(Entry.Value);
	}
}

void SpriteLight::AddFlash(const model::PointLightDef& InDef, const model::Vec2f& InWorldPosition, const float InWorldRadiusPx)
{
	Flashes.Spawn(InDef, InWorldPosition, InWorldRadiusPx);
}

void SpriteLight::UpdateFlashes()
{
	cocos2d::Director* const Director = cocos2d::Director::getInstance();
	if (Director->getTotalFrames() == SeenFrame)
	{
		return;
	}
	SeenFrame = Director->getTotalFrames();
	Flashes.Tick(Director->getDeltaTime());
	for (int Index = 0; Index < model::PointLights::MaxLights; ++Index)
	{
		if (Index >= Flashes.GetCount())
		{
			FlashPoints[static_cast<size_t>(Index)] = cocos2d::Vec4::ZERO;
			continue;
		}
		const model::PointLights::FLight& Current{ Flashes.Get(Index) };
		FlashPoints[static_cast<size_t>(Index)] = cocos2d::Vec4(Current.Position.X, Current.Position.Y, Current.RadiusPx, Flashes.GetStrength(Index));
		FlashColors[static_cast<size_t>(Index)] = ToVec3(Current.Def.Tint);
	}
}

void SpriteLight::SetFlashUniforms(cocos2d::GLProgramState& InState) const
{
	InState.setUniformVec4v("u_flashes", FlashPoints.size(), FlashPoints.data());
	InState.setUniformVec3v("u_flashColors", FlashColors.size(), FlashColors.data());
}

void SpriteLight::Reset()
{
	for (const auto& Entry : States)
	{
		Entry.Value.Texture->release();
		Entry.Value.State->release();
		CC_SAFE_RELEASE(Entry.Value.NormalTexture);
	}
	States.Clear();
	for (const auto& Entry : RecolorStates)
	{
		Entry.Value->release();
	}
	RecolorStates.Clear();
}
} // namespace game
