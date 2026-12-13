#include "model/render/DepthHeights.h"

#include <algorithm>

#include "model/tilemerge/TileMergeSettings.h"
#include "templates/TTemplateHelper.h"

DECLARE_ENUM_RANGE_BY_COUNT(game::model::EDepthCaster)

namespace game::model
{
namespace
{
	constexpr float DefaultWall{ 0.8f };
	constexpr std::array<float, DepthCasterCount> DefaultCasters{ 0.12f, 0.16f, 0.1f, 0.2f, 0.05f, 0.8f, 0.06f, 0.35f, 1.4f };
	constexpr std::array<std::string_view, DepthCasterCount> CasterKeys{ "hull", "turret", "wreck", "bullet", "bonus", "base", "mine", "crate", "building" };
}

DepthHeights::DepthHeights()
	: Casters(DefaultCasters)
{
	Walls.fill(DefaultWall);
	for (const EMergeMaterial Material : TEnumRange<EMergeMaterial>())
	{
		if (IsFloorMaterial(Material))
		{
			Walls[static_cast<std::size_t>(Material)] = 0.0f;
		}
	}
}

void DepthHeights::Load(const IConfigNode& InNode)
{
	if (const IConfigNode* const WallNode = InNode.FindChild("walls"))
	{
		for (const EMergeMaterial Material : TEnumRange<EMergeMaterial>())
		{
			float& Height{ Walls[static_cast<size_t>(Material)] };
			Height = std::clamp(WallNode->GetValueOr(TileMergeSettings::GetMaterialKey(Material), Height), 0.0f, MaxHeight);
		}
	}
	for (const EDepthCaster Caster : TEnumRange<EDepthCaster>())
	{
		SetCaster(Caster, InNode.GetValueOr(GetCasterKey(Caster), GetCaster(Caster)));
	}
	if (const IConfigNode* const ScaleNode = InNode.FindChild("shadow_scale"))
	{
		for (const EDepthCaster Caster : TEnumRange<EDepthCaster>())
		{
			SetShadowScale(Caster, ScaleNode->GetValueOr(GetCasterKey(Caster), GetShadowScale(Caster)));
		}
	}
	if (const IConfigNode* const TiltNode = InNode.FindChild("tilt"))
	{
		for (const EDepthCaster Caster : TEnumRange<EDepthCaster>())
		{
			SetTilted(Caster, TiltNode->GetValueOr(GetCasterKey(Caster), IsTilted(Caster)));
		}
	}
}

bool DepthHeights::IsTilted(const EDepthCaster InCaster) const
{
	return Tilted[static_cast<size_t>(InCaster)];
}

void DepthHeights::SetTilted(const EDepthCaster InCaster, const bool bInTilted)
{
	Tilted[static_cast<size_t>(InCaster)] = bInTilted;
}

float DepthHeights::GetShadowScale(const EDepthCaster InCaster) const
{
	return ShadowScales[static_cast<size_t>(InCaster)];
}

void DepthHeights::SetShadowScale(const EDepthCaster InCaster, const float InScale)
{
	ShadowScales[static_cast<size_t>(InCaster)] = std::clamp(InScale, MinShadowScale, MaxShadowScale);
}

float DepthHeights::GetWall(const EMergeMaterial InMaterial) const
{
	return Walls[static_cast<size_t>(InMaterial)];
}

float DepthHeights::GetCaster(const EDepthCaster InCaster) const
{
	return Casters[static_cast<size_t>(InCaster)];
}

void DepthHeights::SetCaster(const EDepthCaster InCaster, const float InHeight)
{
	Casters[static_cast<size_t>(InCaster)] = std::clamp(InHeight, 0.0f, MaxHeight);
}

std::string_view DepthHeights::GetCasterKey(const EDepthCaster InCaster)
{
	return CasterKeys[static_cast<size_t>(InCaster)];
}

bool DepthHeights::FindCaster(const std::string_view InKey, EDepthCaster& OutCaster)
{
	for (int Index = 0; Index < DepthCasterCount; ++Index)
	{
		if (CasterKeys[static_cast<size_t>(Index)] == InKey)
		{
			OutCaster = static_cast<EDepthCaster>(Index);
			return true;
		}
	}
	return false;
}
} // namespace game::model
