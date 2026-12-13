#pragma once

#include "cocos2d.h"

namespace game::view::cocos
{
/**
 * One GPU pass for the ground shadows of everything that moves: each frame the registered shadow sprites draw their
 * silhouettes into one screen-size render texture at full strength, then that texture is laid over the ground once at
 * the light's opacity, so overlapping shadows do not darken twice. Lives in the objects' layer; the shadows stay where
 * they are in the tree and are hidden in the main pass.
 */
class ShadowLayer : public cocos2d::Node
{
public:
	/** The layer in this parent, created on first use at the ground shadow depth. */
	~ShadowLayer() override;

	static ShadowLayer& Ensure(cocos2d::Node& InParent);
	static ShadowLayer* Find(const cocos2d::Node& InParent);
	/** The layer of the running scene, or nullptr: casters without one keep their own node shadows. */
	static ShadowLayer* GetCurrent();

	/** The shadow is kept hidden in the main pass and drawn by the layer while its owner (the caster) is visible. */
	void Register(cocos2d::Sprite& InShadow, cocos2d::Node& InOwner);
	void Unregister(cocos2d::Sprite& InShadow);
	bool IsRegistered(const cocos2d::Sprite& InShadow) const;
	ssize_t GetShadowCount() const { return Shadows.size(); }

	/** Every visible caster that still stands in the running scene. */
	template <typename Function>
	void ForEachCaster(const Function& InFunction)
	{
		DropOrphans();
		for (cocos2d::Node* const Owner : Owners)
		{
			if (Owner->isVisible() && Owner->getParent())
			{
				InFunction(*Owner);
			}
		}
	}

	void visit(cocos2d::Renderer* InRenderer, const cocos2d::Mat4& InParentTransform, uint32_t InParentFlags) override;
	void onEnter() override;
	void onExit() override;

	static constexpr const char* NodeName = "shadow_layer";

private:
	bool init() override;
	void EnsureTarget(float InScale);
	void DropOrphans();

	cocos2d::Vector<cocos2d::Sprite*> Shadows;
	cocos2d::Vector<cocos2d::Node*> Owners;
	cocos2d::RenderTexture* Target{ nullptr };
	cocos2d::Sprite* Display{ nullptr };
	cocos2d::Size TargetSize;
	cocos2d::CustomCommand ClipOffCommand;
	cocos2d::CustomCommand ClipRestoreCommand;
	bool bScissorWasOn{ false };
	bool bStencilWasOn{ false };
};
} // namespace game::view::cocos
