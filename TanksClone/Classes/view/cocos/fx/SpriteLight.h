#pragma once

#include <array>
#include <cstdint>

#include "math/Vec3.h"
#include "math/Vec4.h"

#include "model/editor/LightFeatures.h"
#include "model/render/PointLights.h"
#include "templates/TContainers.h"

namespace game::model
{
struct Color;
struct Vec2f;
}

namespace cocos2d
{
class GLProgram;
class GLProgramState;
class Sprite;
class Texture2D;
}

namespace game
{
/**
 * Lights sprites from the scene light with one shader: ambient tint, a highlight rim on the edges that face the light and
 * a dark rim on the edges turned away, found from the sprite's alpha. A sprite's turn changes where the light falls in
 * its texture, so turns are rounded to a few directions and each texture and direction shares one program state:
 * sprites of one atlas still batch.
 */
class SpriteLight
{
public:
	~SpriteLight();

	/**
	 * Lights the sprite drawn at InWorldRotationDeg (clockwise), or restores the plain shader when lighting is off.
	 * InRecolor turns the green of the art into that colour, keeping its shading (the player slot colours of a tank).
	 */
	void Apply(cocos2d::Sprite& InSprite, float InWorldRotationDeg, model::LitClass InClass = model::LitClass::Tank, const model::Color* InRecolor = nullptr);
	/** Recolours green sprite art without applying scene lighting. */
	void ApplyRecolor(cocos2d::Sprite& InSprite, const model::Color* InRecolor);
	void Clear(cocos2d::Sprite& InSprite);
	/**
	 * A tank track mark drawn as two ruts pressed into the ground: each is a groove whose two slopes are lit and shaded
	 * by the scene light, so the ground looks bumped there. Null when lighting is off or the floor takes no bump.
	 */
	cocos2d::Sprite* CreateRut(float InRotationDeg);
	bool IsEnabled() const;
	/** A flash of light at a point of the scene (world pixels), from an effect such as a muzzle flash or an explosion. */
	void AddFlash(const model::PointLightDef& InDef, const model::Vec2f& InWorldPosition, float InWorldRadiusPx);
	const model::PointLights& GetFlashes() const { return Flashes; }
	/** Ages the flashes once per frame, however often it is called. */
	void UpdateFlashes();
	void ClearFlashes() { Flashes.Clear(); }

	static int GetDirectionBucket(float InRotationDeg);
	static constexpr int DirectionBuckets = 16;

private:
	struct FLitState
	{
		cocos2d::Texture2D* Texture{ nullptr };
		cocos2d::Texture2D* NormalTexture{ nullptr };
		cocos2d::GLProgramState* State{ nullptr };
		int Bucket{ 0 };
		model::LitClass Class{ model::LitClass::Tank };
		cocos2d::Vec4 Recolor;
	};

	cocos2d::GLProgramState* FindOrMakeRecolor(const model::Color& InRecolor);
	cocos2d::GLProgramState* FindOrMake(cocos2d::Texture2D& InTexture, int InBucket, model::LitClass InClass, const model::Color* InRecolor);
	void SetUniforms(const FLitState& InLit) const;
	void Reset();
	bool PrepareRut();
	void RefreshIfChanged();
	void SetFlashUniforms(cocos2d::GLProgramState& InState) const;

	cocos2d::GLProgram* Program{ nullptr };
	cocos2d::GLProgram* RecolorProgram{ nullptr };
	cocos2d::GLProgram* RutProgram{ nullptr };
	cocos2d::GLProgramState* RutState{ nullptr };
	cocos2d::Texture2D* RutTexture{ nullptr };
	TMap<std::uint64_t, FLitState> States;
	TMap<std::uint32_t, cocos2d::GLProgramState*> RecolorStates;
	std::uint32_t SeenRevision{ 0 };
	model::PointLights Flashes;
	unsigned int SeenFrame = 0;
	// The program states keep pointers to these arrays, so they live as long as the manager.
	std::array<cocos2d::Vec4, model::PointLights::MaxLights> FlashPoints{};
	std::array<cocos2d::Vec3, model::PointLights::MaxLights> FlashColors{};
};
} // namespace game
