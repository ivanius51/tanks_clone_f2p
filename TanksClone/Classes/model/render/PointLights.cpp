#include "model/render/PointLights.h"

#include <algorithm>

#include "templates/TContainers.h"

namespace game::model
{
namespace
{
	constexpr size_t ColorChannels{ 3 };
}

PointLightDef PointLightDef::FromNode(const IConfigNode& InNode)
{
	PointLightDef Result;
	TArray<int> Channels;
	InNode.TryRead("color", Channels);
	if (Channels.Size() >= ColorChannels)
	{
		const auto Channel = [&Channels](const size_t InIndex)
		{
			return static_cast<std::uint8_t>(std::clamp(Channels[InIndex], 0, 255));
		};
		Result.Tint = { Channel(0), Channel(1), Channel(2) };
	}
	Result.RadiusTiles = std::max(0.0f, InNode.GetValueOr("radius_tiles", Result.RadiusTiles));
	Result.Intensity = std::max(0.0f, InNode.GetValueOr("intensity", Result.Intensity));
	Result.Life = std::max(0.0f, InNode.GetValueOr("life", Result.Life));
	return Result;
}

void PointLights::Spawn(const PointLightDef& InDef, const Vec2f& InPosition, const float InRadiusPx)
{
	if (!InDef.IsValid() || InRadiusPx <= 0.0f)
	{
		return;
	}
	const int Slot{ Count < MaxLights ? Count++ : FindWeakest() };
	Lights[static_cast<size_t>(Slot)] = { InPosition, InRadiusPx, InDef, 0.0f };
}

void PointLights::Tick(const float InDelta)
{
	int Kept{ 0 };
	for (int Index = 0; Index < Count; ++Index)
	{
		FLight Current{ Lights[static_cast<size_t>(Index)] };
		Current.Age += InDelta;
		if (Current.Age < Current.Def.Life)
		{
			Lights[static_cast<size_t>(Kept++)] = Current;
		}
	}
	Count = Kept;
}

float PointLights::GetStrength(const int InIndex) const
{
	const FLight& Current{ Get(InIndex) };
	return Current.Def.Intensity * std::max(0.0f, 1.0f - Current.Age / Current.Def.Life);
}

int PointLights::FindWeakest() const
{
	int Weakest{ 0 };
	for (int Index = 1; Index < Count; ++Index)
	{
		if (GetStrength(Index) < GetStrength(Weakest))
		{
			Weakest = Index;
		}
	}
	return Weakest;
}
} // namespace game::model
