#pragma once

#include <array>
#include <string_view>

#include "model/ConfigNode.h"
#include "model/TileMergeSettings.h"

namespace game::model
{
/** The things that stand above the ground and cast a shadow, besides walls. */
enum class DepthCaster
{
	Hull,
	Turret,
	Wreck,
	Bullet,
	Bonus,
	Base
};

inline constexpr int DepthCasterCount = 6;

/** How tall everything is, in tiles: walls by merge material and the other casters; the turret is its height above the hull. */
class DepthHeights
{
public:
	DepthHeights();

	void Load(const IConfigNode& InNode);

	float GetWall(MergeMaterial InMaterial) const;
	float GetCaster(DepthCaster InCaster) const;
	void SetCaster(DepthCaster InCaster, float InHeight);

	static std::string_view GetCasterKey(DepthCaster InCaster);
	static bool FindCaster(std::string_view InKey, DepthCaster& OutCaster);

	static constexpr float MaxHeight = 4.0f;

private:
	std::array<float, MergeMaterialCount> Walls{};
	std::array<float, DepthCasterCount> Casters{};
};
} // namespace game::model
