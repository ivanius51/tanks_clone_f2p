#pragma once

#include <array>
#include <string_view>

#include "model/base/ConfigNode.h"
#include "model/tilemerge/TileMergeSettingsFwd.h"

namespace game::model
{
/** The things that stand above the ground and cast a shadow, besides walls. */
enum class EDepthCaster
{
	Hull,
	Turret,
	Wreck,
	Bullet,
	Pickup,
	Base,
	Mine,
	Crate,
	Building,
	Count
};
inline constexpr int DepthCasterCount = static_cast<int>(EDepthCaster::Count);

/** How tall everything is, in tiles: walls by merge material and the other casters; the turret is its height above the hull. */
class DepthHeights
{
public:
	DepthHeights();

	void Load(const IConfigNode& InNode);

	float GetWall(EMergeMaterial InMaterial) const;
	float GetCaster(EDepthCaster InCaster) const;
	void SetCaster(EDepthCaster InCaster, float InHeight);
	/** How much larger than the caster its ground shadow is drawn ("shadow_scale"). */
	float GetShadowScale(EDepthCaster InCaster) const;
	void SetShadowScale(EDepthCaster InCaster, float InScale);
	/** Whether a small caster is drawn tilted like the tanks: squashed by the camera, with its dark side below ("tilt"). */
	bool IsTilted(EDepthCaster InCaster) const;
	void SetTilted(EDepthCaster InCaster, bool bInTilted);

	static std::string_view GetCasterKey(EDepthCaster InCaster);
	static bool FindCaster(std::string_view InKey, EDepthCaster& OutCaster);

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
