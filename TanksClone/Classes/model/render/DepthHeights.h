#pragma once

#include <array>
#include <string_view>

#include "model/base/ConfigNode.h"
#include "model/tilemerge/TileMergeSettings.h"

namespace game::model
{
/** The things that stand above the ground and cast a shadow, besides walls. */
enum class DepthCaster
{
	Hull,
	Turret,
	Wreck,
	Bullet,
	Pickup,
	Base,
	Mine,
	Crate,
	Building
};

inline constexpr int DepthCasterCount = 9;

/** How tall everything is, in tiles: walls by merge material and the other casters; the turret is its height above the hull. */
class DepthHeights
{
public:
	DepthHeights();

	void Load(const IConfigNode& InNode);

	float GetWall(MergeMaterial InMaterial) const;
	float GetCaster(DepthCaster InCaster) const;
	void SetCaster(DepthCaster InCaster, float InHeight);
	/** How much larger than the caster its ground shadow is drawn ("shadow_scale"). */
	float GetShadowScale(DepthCaster InCaster) const;
	void SetShadowScale(DepthCaster InCaster, float InScale);
	/** Whether a small caster is drawn tilted like the tanks: squashed by the camera, with its dark side below ("tilt"). */
	bool IsTilted(DepthCaster InCaster) const;
	void SetTilted(DepthCaster InCaster, bool bInTilted);

	static std::string_view GetCasterKey(DepthCaster InCaster);
	static bool FindCaster(std::string_view InKey, DepthCaster& OutCaster);

	static constexpr float MaxHeight = 4.0f;
	static constexpr float MinShadowScale = 0.25f;
	static constexpr float MaxShadowScale = 4.0f;

private:
	std::array<float, MergeMaterialCount> Walls{};
	std::array<float, DepthCasterCount> Casters{};
	std::array<bool, DepthCasterCount> Tilted{};
	std::array<float, DepthCasterCount> ShadowScales{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
};
} // namespace game::model
