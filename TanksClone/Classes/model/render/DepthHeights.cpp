#include "model/render/DepthHeights.h"

#include <algorithm>

namespace game::model
{
namespace
{
	constexpr float DefaultWall = 0.8f;
	constexpr std::array<float, DepthCasterCount> DefaultCasters{ 0.12f, 0.16f, 0.1f, 0.2f, 0.05f, 0.8f, 0.06f, 0.35f, 1.4f };
	constexpr std::array<std::string_view, DepthCasterCount> CasterKeys{ "hull", "turret", "wreck", "bullet", "bonus", "base", "mine", "crate", "building" };
}

DepthHeights::DepthHeights()
	: Casters(DefaultCasters)
{
	Walls.fill(DefaultWall);
	for (int Index = 0; Index < MergeMaterialCount; ++Index)
	{
		if (IsFloorMaterial(static_cast<MergeMaterial>(Index)))
		{
			Walls[static_cast<size_t>(Index)] = 0.0f;
		}
	}
}

void DepthHeights::Load(const IConfigNode& InNode)
{
	if (const IConfigNode* const WallNode = InNode.FindChild("walls"))
	{
		for (int Index = 0; Index < MergeMaterialCount; ++Index)
		{
			float& Height = Walls[static_cast<size_t>(Index)];
			Height = std::clamp(WallNode->GetValueOr(TileMergeSettings::GetMaterialKey(static_cast<MergeMaterial>(Index)), Height), 0.0f, MaxHeight);
		}
	}
	for (int Index = 0; Index < DepthCasterCount; ++Index)
	{
		const DepthCaster Caster = static_cast<DepthCaster>(Index);
		SetCaster(Caster, InNode.GetValueOr(GetCasterKey(Caster), GetCaster(Caster)));
	}
	if (const IConfigNode* const ScaleNode = InNode.FindChild("shadow_scale"))
	{
		for (int Index = 0; Index < DepthCasterCount; ++Index)
		{
			const DepthCaster Caster = static_cast<DepthCaster>(Index);
			SetShadowScale(Caster, ScaleNode->GetValueOr(GetCasterKey(Caster), GetShadowScale(Caster)));
		}
	}
	if (const IConfigNode* const TiltNode = InNode.FindChild("tilt"))
	{
		for (int Index = 0; Index < DepthCasterCount; ++Index)
		{
			const DepthCaster Caster = static_cast<DepthCaster>(Index);
			SetTilted(Caster, TiltNode->GetValueOr(GetCasterKey(Caster), IsTilted(Caster)));
		}
	}
}

bool DepthHeights::IsTilted(const DepthCaster InCaster) const
{
	return Tilted[static_cast<size_t>(InCaster)];
}

void DepthHeights::SetTilted(const DepthCaster InCaster, const bool bInTilted)
{
	Tilted[static_cast<size_t>(InCaster)] = bInTilted;
}

float DepthHeights::GetShadowScale(const DepthCaster InCaster) const
{
	return ShadowScales[static_cast<size_t>(InCaster)];
}

void DepthHeights::SetShadowScale(const DepthCaster InCaster, const float InScale)
{
	ShadowScales[static_cast<size_t>(InCaster)] = std::clamp(InScale, MinShadowScale, MaxShadowScale);
}

float DepthHeights::GetWall(const MergeMaterial InMaterial) const
{
	return Walls[static_cast<size_t>(InMaterial)];
}

float DepthHeights::GetCaster(const DepthCaster InCaster) const
{
	return Casters[static_cast<size_t>(InCaster)];
}

void DepthHeights::SetCaster(const DepthCaster InCaster, const float InHeight)
{
	Casters[static_cast<size_t>(InCaster)] = std::clamp(InHeight, 0.0f, MaxHeight);
}

std::string_view DepthHeights::GetCasterKey(const DepthCaster InCaster)
{
	return CasterKeys[static_cast<size_t>(InCaster)];
}

bool DepthHeights::FindCaster(const std::string_view InKey, DepthCaster& OutCaster)
{
	for (int Index = 0; Index < DepthCasterCount; ++Index)
	{
		if (CasterKeys[static_cast<size_t>(Index)] == InKey)
		{
			OutCaster = static_cast<DepthCaster>(Index);
			return true;
		}
	}
	return false;
}
} // namespace game::model
