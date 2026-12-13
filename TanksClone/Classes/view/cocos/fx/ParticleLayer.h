#pragma once

#include <string>

#include "cocos2d.h"

#include "model/render/Particles.h"

namespace game::view::cocos
{
/**
 * Draws the particles of a battle: debris and sparks of hits and blasts, scorch marks, and the weather of the level's
 * tileset falling from above (configs/looks/weather.json). Marks lie under the tanks, everything else flies over them.
 */
class ParticleLayer : public cocos2d::Node
{
public:
	static ParticleLayer* Create(cocos2d::Node& InWorld, const cocos2d::Size& InArea, const std::string& InTileset);
	/** The layer of the running scene, or nullptr. */
	static ParticleLayer* GetCurrent();

	/** InPosition and InShotDirection are in the world's space; InNode is the effect's "particles" list. */
	void Burst(const model::IConfigNode& InNode, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection);

	void update(float InDelta) override;
	void onEnter() override;
	void onExit() override;

private:
	struct WeatherKind
	{
		model::ParticleDef Def;
		/** Particles born each second over one tile of the map. */
		float Rate{ 0.0f };
		model::Vec2f Wind;
		float Sway{ 0.0f };
		float Linger{ 0.4f };
		float Owed{ 0.0f };
	};

	bool InitLayer(cocos2d::Node& InWorld, const cocos2d::Size& InArea, const std::string& InTileset);
	void LoadWeather(const std::string& InTileset);
	void SpawnWeather(float InDelta);
	void Redraw();

	model::ParticleField Field;
	TArray<WeatherKind> Weather;
	cocos2d::Size Area;
	cocos2d::DrawNode* Marks{ nullptr };
	cocos2d::DrawNode* Air{ nullptr };
};
} // namespace game::view::cocos
