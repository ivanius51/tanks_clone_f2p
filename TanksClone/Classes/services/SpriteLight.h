#pragma once

#include <cstdint>

#include "templates/TContainers.h"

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

	/** Lights the sprite drawn at InWorldRotationDeg (clockwise), or restores the plain shader when lighting is off. */
	void Apply(cocos2d::Sprite& InSprite, float InWorldRotationDeg);
	void Clear(cocos2d::Sprite& InSprite);
	bool IsEnabled() const;

	static int GetDirectionBucket(float InRotationDeg);
	static constexpr int DirectionBuckets = 16;

private:
	struct FLitState
	{
		cocos2d::Texture2D* Texture = nullptr;
		cocos2d::GLProgramState* State = nullptr;
		int Bucket = 0;
	};

	cocos2d::GLProgramState* FindOrMake(cocos2d::Texture2D& InTexture, int InBucket);
	void SetUniforms(const FLitState& InLit) const;
	void Reset();
	void RefreshIfChanged();

	cocos2d::GLProgram* Program = nullptr;
	TMap<std::uint64_t, FLitState> States;
	std::uint32_t SeenRevision = 0;
};
} // namespace game
