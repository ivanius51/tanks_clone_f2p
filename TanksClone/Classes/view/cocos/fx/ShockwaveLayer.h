#pragma once

#include "cocos2d.h"

#include "model/render/Shockwaves.h"

namespace game::view::cocos
{
/**
 * Bends what has been drawn around explosions. While a ring is alive it copies the screen into a texture and redraws the
 * ring from that copy with the pixels pushed outwards; with no ring it costs nothing. Put it above everything it bends.
 */
class ShockwaveLayer : public cocos2d::Node
{
public:
	static ShockwaveLayer* Create();
	/** The layer of the running scene, or nullptr. */
	static ShockwaveLayer* GetCurrent();

	/** InPosition is in the layer's parent space. */
	void Spawn(const model::ShockwaveDef& InDef, const cocos2d::Vec2& InPosition);

	void update(float InDelta) override;
	void draw(cocos2d::Renderer* InRenderer, const cocos2d::Mat4& InTransform, uint32_t InFlags) override;
	void onEnter() override;
	void onExit() override;
	~ShockwaveLayer() override;

private:
	bool init() override;
	void Render();

	model::Shockwaves Waves;
	cocos2d::GLProgram* Program{ nullptr };
	cocos2d::CustomCommand Command;
	cocos2d::Mat4 ToClip;
	GLuint Copy{ 0 };
	int CopyWidth{ 0 };
	int CopyHeight{ 0 };
};
} // namespace game::view::cocos
