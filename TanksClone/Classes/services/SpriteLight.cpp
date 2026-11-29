#include "services/SpriteLight.h"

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
	constexpr float FullTurnDeg = 360.0f;
	constexpr float ColorScale = 1.0f / 255.0f;
	constexpr std::size_t MaxCachedStates = 512;
	constexpr float DegToRad = 3.14159265f / 180.0f;
	constexpr std::string_view ColorSuffix = ".png";
	constexpr std::string_view NormalSuffix = "_n.png";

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
const vec3 Luma = vec3(0.299, 0.587, 0.114);
void main()
{
	vec4 Texel = texture2D(CC_Texture0, v_texCoord);
	vec4 Toward = texture2D(CC_Texture0, v_texCoord + u_lightStep);
	vec4 Away = texture2D(CC_Texture0, v_texCoord - u_lightStep);
	float Rim = clamp(Texel.a - Toward.a, 0.0, 1.0);
	float Dark = clamp(Texel.a - Away.a, 0.0, 1.0);
	float Bump = dot(Away.rgb - Toward.rgb, Luma) * Toward.a * Away.a;
	vec3 Lit = mix(Texel.rgb * u_ambient, u_highlight.rgb * Texel.a, Rim * u_highlight.a);
	float Shaping = 1.0 - Dark * u_edge.x;
	if (u_normalMode.z > 0.5)
	{
		vec3 Normal = texture2D(u_normals, v_texCoord).rgb * 2.0 - 1.0;
		Shaping += (dot(Normal, u_light) - u_light.z) * u_edge.y;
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
		Glow += u_flashColors[Index] * (Fall * Fall * Flash.w);
	}
	Lit += Texel.rgb * Glow * u_flashOn;
	gl_FragColor = v_fragmentColor * vec4(Lit, Texel.a);
}
)";

	cocos2d::Vec3 ToVec3(const model::Color InColor)
	{
		return { InColor.R * ColorScale, InColor.G * ColorScale, InColor.B * ColorScale };
	}

	cocos2d::Texture2D* LoadNormalTexture(cocos2d::Texture2D& InTexture)
	{
		cocos2d::TextureCache* const Cache = cocos2d::Director::getInstance()->getTextureCache();
		std::string Path = Cache->getTextureFilePath(&InTexture);
		if ( Path.size() <= ColorSuffix.size() || Path.compare(Path.size() - ColorSuffix.size(), ColorSuffix.size(), ColorSuffix) != 0 )
		{
			return nullptr;
		}
		Path.replace(Path.size() - ColorSuffix.size(), ColorSuffix.size(), NormalSuffix);
		return cocos2d::FileUtils::getInstance()->isFileExist(Path) ? Cache->addImage(Path) : nullptr;
	}

	std::uint64_t MakeKey(const cocos2d::Texture2D& InTexture, const int InBucket, const model::LitClass InClass)
	{
		return (static_cast<std::uint64_t>(InTexture.getName()) << 8) | (static_cast<std::uint64_t>(InClass) << 5) | static_cast<std::uint64_t>(InBucket);
	}
}

SpriteLight::~SpriteLight()
{
	Reset();
	if ( Program )
	{
		Program->release();
	}
}

bool SpriteLight::IsEnabled() const
{
	DepthLook& Depth = GameContext::Get<DepthLook>();
	return Depth.IsTiltEnabled() && Depth.GetSettings().IsLightShaderEnabled();
}

int SpriteLight::GetDirectionBucket(const float InRotationDeg)
{
	const float Step = FullTurnDeg / DirectionBuckets;
	const int Bucket = static_cast<int>(std::lround(InRotationDeg / Step)) % DirectionBuckets;
	return Bucket < 0 ? Bucket + DirectionBuckets : Bucket;
}

void SpriteLight::Apply(cocos2d::Sprite& InSprite, const float InWorldRotationDeg, const model::LitClass InClass)
{
	cocos2d::Texture2D* const Texture = InSprite.getTexture();
	if ( !Texture || !IsEnabled() )
	{
		Clear(InSprite);
		return;
	}
	RefreshIfChanged();
	UpdateFlashes();
	if ( cocos2d::GLProgramState* const State = FindOrMake(*Texture, GetDirectionBucket(InWorldRotationDeg), InClass) )
	{
		InSprite.setGLProgramState(State);
	}
}

void SpriteLight::Clear(cocos2d::Sprite& InSprite)
{
	if ( !Program || InSprite.getGLProgram() != Program )
	{
		return;
	}
	InSprite.setGLProgramState(cocos2d::GLProgramState::getOrCreateWithGLProgramName(cocos2d::GLProgram::SHADER_NAME_POSITION_TEXTURE_COLOR_NO_MVP, InSprite.getTexture()));
}

cocos2d::GLProgramState* SpriteLight::FindOrMake(cocos2d::Texture2D& InTexture, const int InBucket, const model::LitClass InClass)
{
	const std::uint64_t Key = MakeKey(InTexture, InBucket, InClass);
	if ( FLitState* const Found = States.Find(Key); Found && Found->Texture == &InTexture )
	{
		return Found->State;
	}
	if ( !Program )
	{
		Program = cocos2d::GLProgram::createWithByteArrays(LitVertex, LitFragment);
		if ( !Program )
		{
			return nullptr;
		}
		Program->retain();
	}
	if ( States.Size() >= MaxCachedStates )
	{
		Reset();
	}
	FLitState Lit;
	Lit.Texture = &InTexture;
	Lit.State = cocos2d::GLProgramState::create(Program);
	Lit.Bucket = InBucket;
	Lit.Class = InClass;
	InTexture.retain();
	Lit.State->retain();
	Lit.NormalTexture = LoadNormalTexture(InTexture);
	if ( Lit.NormalTexture )
	{
		Lit.NormalTexture->retain();
		Lit.State->setUniformTexture("u_normals", Lit.NormalTexture);
	}
	SetUniforms(Lit);
	SetFlashUniforms(*Lit.State);
	if ( FLitState* const Stale = States.Find(Key) )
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
	const model::DepthLookSettings& Settings = GameContext::Get<DepthLook>().GetSettings();
	const model::SceneLight& Light = Settings.GetLight();
	const model::Vec2f Direction = Light.GetTextureDirection(static_cast<float>(InLit.Bucket) * FullTurnDeg / DirectionBuckets);
	const float StepU = Light.GetRimPx() / static_cast<float>(InLit.Texture->getPixelsWide());
	const float StepV = Light.GetRimPx() / static_cast<float>(InLit.Texture->getPixelsHigh());
	InLit.State->setUniformVec2("u_lightStep", cocos2d::Vec2(Direction.X * StepU, Direction.Y * StepV));
	InLit.State->setUniformVec3("u_ambient", ToVec3(Settings.GetWorldGrade()));
	const model::LightFeatures Features = Settings.GetFeatures(InLit.Class);
	const cocos2d::Vec3 Highlight = ToVec3(Light.GetHighlight());
	InLit.State->setUniformVec4("u_highlight", cocos2d::Vec4(Highlight.x, Highlight.y, Highlight.z, Features.bHighlight ? Light.GetHighlightStrength() : 0.0f));
	InLit.State->setUniformVec2("u_edge", cocos2d::Vec2(Features.bDarkEdge ? Light.GetEdgeDark() : 0.0f, Features.bBump ? Light.GetBumpStrength() : 0.0f));
	InLit.State->setUniformFloat("u_flashOn", Features.bFlashes ? 1.0f : 0.0f);
	const float Elevation = Light.GetElevationDeg() * DegToRad;
	InLit.State->setUniformVec3("u_light", cocos2d::Vec3(Direction.X * std::cos(Elevation), Direction.Y * std::cos(Elevation), std::sin(Elevation)));
	const bool bUseNormals = InLit.NormalTexture && Features.bNormalMap;
	InLit.State->setUniformVec3("u_normalMode", cocos2d::Vec3(0.0f, 0.0f, bUseNormals ? 1.0f : 0.0f));
}

void SpriteLight::RefreshIfChanged()
{
	const std::uint32_t Revision = GameContext::Get<DepthLook>().GetRevision();
	if ( Revision == SeenRevision )
	{
		return;
	}
	SeenRevision = Revision;
	for ( const auto& Entry : States )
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
	if ( Director->getTotalFrames() == SeenFrame )
	{
		return;
	}
	SeenFrame = Director->getTotalFrames();
	Flashes.Tick(Director->getDeltaTime());
	for ( int Index = 0; Index < model::PointLights::MaxLights; ++Index )
	{
		if ( Index >= Flashes.GetCount() )
		{
			FlashPoints[static_cast<size_t>(Index)] = cocos2d::Vec4::ZERO;
			continue;
		}
		const model::PointLights::FLight& Current = Flashes.Get(Index);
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
	for ( const auto& Entry : States )
	{
		Entry.Value.Texture->release();
		Entry.Value.State->release();
		CC_SAFE_RELEASE(Entry.Value.NormalTexture);
	}
	States.Clear();
}
} // namespace game
