#pragma once

#include "cocos2d.h"

namespace game::view::cocos
{
/**
 * One rule for every shadow: walls and casters are drawn into off-screen height images, then each screen pixel looks
 * towards the sun and is shaded when something there is tall enough to hide it. So a wall shades the tank beside it and
 * nothing shades what is as high as itself. Casters are those registered with the ShadowLayer, which is hidden while
 * this pass runs, as are the walls' own shadows. On when the light's "height_pass" is set.
 */
class HeightShadowLayer : public cocos2d::Node
{
public:
	/** InWalls and InWallShadows are siblings in the world node the layer is added to. */
	static HeightShadowLayer* Create(cocos2d::Node& InWalls, cocos2d::Node& InWallShadows);
	~HeightShadowLayer() override;

	void visit(cocos2d::Renderer* InRenderer, const cocos2d::Mat4& InParentTransform, uint32_t InParentFlags) override;

private:
	bool Setup(cocos2d::Node& InWalls, cocos2d::Node& InWallShadows);

	cocos2d::Node* Walls{ nullptr };
	cocos2d::Node* WallShadows{ nullptr };
	cocos2d::RenderTexture* WallHeights{ nullptr };
	cocos2d::RenderTexture* CasterHeights{ nullptr };
	/** Buildings: a solid stand-in per building, its height share in red. */
	cocos2d::RenderTexture* BuildingHeights{ nullptr };
	cocos2d::Sprite* Display{ nullptr };
	cocos2d::Size TargetSize;
	cocos2d::GLProgramState* State{ nullptr };
	cocos2d::CustomCommand ClipOffCommand;
	cocos2d::CustomCommand ClipRestoreCommand;
	bool bScissorWasOn{ false };
	bool bStencilWasOn{ false };
	bool bWasOn{ false };
};
} // namespace game::view::cocos
