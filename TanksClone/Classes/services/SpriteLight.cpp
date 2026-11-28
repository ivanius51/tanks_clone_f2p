#include "services/SpriteLight.h"

#include <cmath>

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

	const char* const LitFragment = R"(
#ifdef GL_ES
precision mediump float;
#endif
varying vec4 v_fragmentColor;
varying vec2 v_texCoord;
uniform vec2 u_lightStep;
uniform vec3 u_ambient;
uniform vec4 u_highlight;
uniform float u_edgeDark;
void main()
{
	vec4 Texel = texture2D(CC_Texture0, v_texCoord);
	float Toward = texture2D(CC_Texture0, v_texCoord + u_lightStep).a;
	float Away = texture2D(CC_Texture0, v_texCoord - u_lightStep).a;
	float Rim = clamp(Texel.a - Toward, 0.0, 1.0);
	float Dark = clamp(Texel.a - Away, 0.0, 1.0);
	vec3 Lit = mix(Texel.rgb * u_ambient, u_highlight.rgb * Texel.a, Rim * u_highlight.a);
	Lit *= 1.0 - Dark * u_edgeDark;
	gl_FragColor = v_fragmentColor * vec4(Lit, Texel.a);
}
)";

	cocos2d::Vec3 ToVec3(const model::Color InColor)
	{
		return { InColor.R * ColorScale, InColor.G * ColorScale, InColor.B * ColorScale };
	}

	std::uint64_t MakeKey(const cocos2d::Texture2D& InTexture, const int InBucket)
	{
		return (static_cast<std::uint64_t>(InTexture.getName()) << 8) | static_cast<std::uint64_t>(InBucket);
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

void SpriteLight::Apply(cocos2d::Sprite& InSprite, const float InWorldRotationDeg)
{
	cocos2d::Texture2D* const Texture = InSprite.getTexture();
	if ( !Texture || !IsEnabled() )
	{
		Clear(InSprite);
		return;
	}
	RefreshIfChanged();
	if ( cocos2d::GLProgramState* const State = FindOrMake(*Texture, GetDirectionBucket(InWorldRotationDeg)) )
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

cocos2d::GLProgramState* SpriteLight::FindOrMake(cocos2d::Texture2D& InTexture, const int InBucket)
{
	const std::uint64_t Key = MakeKey(InTexture, InBucket);
	if ( FLitState* const Found = States.Find(Key); Found && Found->Texture == &InTexture )
	{
		return Found->State;
	}
	if ( !Program )
	{
		Program = cocos2d::GLProgram::createWithByteArrays(cocos2d::ccPositionTextureColor_noMVP_vert, LitFragment);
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
	InTexture.retain();
	Lit.State->retain();
	SetUniforms(Lit);
	if ( FLitState* const Stale = States.Find(Key) )
	{
		Stale->Texture->release();
		Stale->State->release();
	}
	States.InsertOrAssign(Key, Lit);
	return Lit.State;
}

void SpriteLight::SetUniforms(const FLitState& InLit) const
{
	const model::SceneLight& Light = GameContext::Get<DepthLook>().GetSettings().GetLight();
	const model::Vec2f Direction = Light.GetTextureDirection(static_cast<float>(InLit.Bucket) * FullTurnDeg / DirectionBuckets);
	const float StepU = Light.GetRimPx() / static_cast<float>(InLit.Texture->getPixelsWide());
	const float StepV = Light.GetRimPx() / static_cast<float>(InLit.Texture->getPixelsHigh());
	InLit.State->setUniformVec2("u_lightStep", cocos2d::Vec2(Direction.X * StepU, Direction.Y * StepV));
	InLit.State->setUniformVec3("u_ambient", ToVec3(Light.GetAmbient()));
	const cocos2d::Vec3 Highlight = ToVec3(Light.GetHighlight());
	InLit.State->setUniformVec4("u_highlight", cocos2d::Vec4(Highlight.x, Highlight.y, Highlight.z, Light.GetHighlightStrength()));
	InLit.State->setUniformFloat("u_edgeDark", Light.GetEdgeDark());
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

void SpriteLight::Reset()
{
	for ( const auto& Entry : States )
	{
		Entry.Value.Texture->release();
		Entry.Value.State->release();
	}
	States.Clear();
}
} // namespace game
