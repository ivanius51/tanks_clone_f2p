#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "model/base/ConfigNode.h"
#include "model/base/MathTypes.h"

namespace game::model
{
/** A short light flash from an effect (muzzle flash, explosion), read from the effect's "light" node. */
struct PointLightDef
{
	Color Tint{ 255, 255, 255 };
	float RadiusTiles{ 0.0f };
	float Intensity{ 0.0f };
	float Life{ 0.0f };

	static PointLightDef FromNode(const IConfigNode& InNode);
	bool IsValid() const { return RadiusTiles > 0.0f && Intensity > 0.0f && Life > 0.0f; }
};

/**
 * The few light flashes alive in the scene. Each fades out over its life; when all slots are taken the weakest one
 * gives its place to a new flash. The sprite light shader reads them every frame.
 */
class PointLights
{
public:
	static constexpr int MaxLights = 4;

	struct FLight
	{
		Vec2f Position;
		float RadiusPx{ 0.0f };
		PointLightDef Def;
		float Age{ 0.0f };
	};

	void Spawn(const PointLightDef& InDef, const Vec2f& InPosition, float InRadiusPx);
	void Tick(float InDelta);
	void Clear() { Count = 0; }

	int GetCount() const { return Count; }
	const FLight& Get(const int InIndex) const { return Lights[static_cast<size_t>(InIndex)]; }
	float GetStrength(int InIndex) const;
	/** Away from the flashes that reach this point; longer the nearer and stronger they are, at most about 1.5. */
	Vec2f GetShadowPush(const Vec2f& InAt) const
	{
		Vec2f Result(0.0f, 0.0f);
		for (int Index = 0; Index < Count; ++Index)
		{
			const FLight& Light{ Get(Index) };
			const float X{ InAt.X - Light.Position.X };
			const float Y{ InAt.Y - Light.Position.Y };
			const float Distance{ std::hypot(X, Y) };
			if (Distance > 1.0f && Distance < Light.RadiusPx)
			{
				const float Weight{ std::min(1.5f, GetStrength(Index)) * (1.0f - Distance / Light.RadiusPx) / Distance };
				Result = Vec2f(Result.X + X * Weight, Result.Y + Y * Weight);
			}
		}
		return Result;
	}

private:
	int FindWeakest() const;

	std::array<FLight, MaxLights> Lights{};
	int Count{ 0 };
};
} // namespace game::model
