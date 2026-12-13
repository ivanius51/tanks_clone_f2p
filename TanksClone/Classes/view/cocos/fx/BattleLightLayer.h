#pragma once

#include "cocos2d.h"

#include "model/base/MathTypes.h"
#include "model/render/BulletTrail.h"
#include "model/render/ShadowCast.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
/** Tunables of bullet trails and moving lights ("trail" and "dynamic_light" in configs/looks/depth_look.json). */
struct BattleLightSettings
{
	float TrailTiles{ 1.3f };
	float TrailWidth{ 3.0f };
	/** How much wider and stronger trails are while time is slowed. */
	float TrailSlowBoost{ 1.8f };
	model::Color PlayerTrail{ 255, 225, 150 };
	model::Color EnemyTrail{ 255, 140, 110 };
	int MaxLights{ 10 };
	float BulletRadiusTiles{ 1.6f };
	float BulletIntensity{ 0.55f };
	bool bTankShadows{ true };

	static BattleLightSettings Load();
};

/**
 * Draws what moves with light in a battle: the trails of flying bullets, and pools of light from flashes and bullets
 * that walls and tanks cast shadows in. Each light is clipped by the stencil of its own shadows, so no extra shader or
 * render texture is needed.
 */
class BattleLightLayer
{
public:
	/** Both nodes become children of InWorld. */
	void Attach(cocos2d::Node& InWorld);
	void Update(float InWorldTimeScale);
	/** Whether this layer draws the pools of flashes, so effects need not add their own. */
	static bool DrawsFlashes();

private:
	struct FPool
	{
		cocos2d::ClippingNode* Clip{ nullptr };
		cocos2d::DrawNode* Shadows{ nullptr };
		cocos2d::Sprite* Light{ nullptr };
	};

	struct FSource
	{
		model::Vec2f Position;
		float Radius{ 0.0f };
		float Strength{ 0.0f };
		model::Color Tint;
	};

	struct FTrail
	{
		const void* Bullet{ nullptr };
		model::BulletTrail Trail;
		bool bSeen{ false };
	};

	void UpdateTrails(float InWorldTimeScale, TArray<FSource>& OutSources);
	void UpdateLights(TArray<FSource>& InOutSources);
	void CollectBlocks();
	bool AddPool();

	BattleLightSettings Settings;
	cocos2d::Node* World{ nullptr };
	cocos2d::Node* Lights{ nullptr };
	cocos2d::DrawNode* TrailDraw{ nullptr };
	TArray<FPool> Pools;
	TArray<FTrail> Trails;
	TArray<model::RectF> Blocks;
	TArray<model::ShadowQuad> Quads;
};
} // namespace game::view::cocos
