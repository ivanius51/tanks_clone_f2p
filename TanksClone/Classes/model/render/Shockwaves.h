#pragma once

#include <algorithm>
#include <array>

#include "model/base/ConfigNode.h"
#include "model/base/MathTypes.h"

namespace game::model
{
/** A ring that bends the picture as it runs outwards, read from an effect's "shockwave" node. */
struct ShockwaveDef
{
	float RadiusTiles{ 0.0f };
	float WidthTiles{ 0.7f };
	/** How far the picture is pushed at its strongest. */
	float PushTiles{ 0.18f };
	float Life{ 0.45f };

	static ShockwaveDef FromNode(const IConfigNode& InNode)
	{
		ShockwaveDef Result;
		Result.RadiusTiles = InNode.GetValueOr("radius_tiles", Result.RadiusTiles);
		Result.WidthTiles = InNode.GetValueOr("width_tiles", Result.WidthTiles);
		Result.PushTiles = InNode.GetValueOr("push_tiles", Result.PushTiles);
		Result.Life = InNode.GetValueOr("life", Result.Life);
		return Result;
	}
};

/** The rings alive now; the oldest gives its place when all are taken. */
class Shockwaves
{
public:
	static constexpr int MaxWaves = 6;

	struct FWave
	{
		Vec2f Position;
		ShockwaveDef Def;
		float Age{ 0.0f };

		/** Fast at first, slowing as it spreads. */
		float GetRadiusTiles() const
		{
			const float Left{ 1.0f - Age / Def.Life };
			return Def.RadiusTiles * (1.0f - Left * Left);
		}
		float GetPushTiles() const { return Def.PushTiles * (1.0f - Age / Def.Life); }
	};

	void Spawn(const ShockwaveDef& InDef, const Vec2f& InPosition)
	{
		if (InDef.RadiusTiles <= 0.0f || InDef.Life <= 0.0f)
		{
			return;
		}
		int Slot{ Count };
		if (Count == MaxWaves)
		{
			Slot = 0;
			for (int Index = 1; Index < Count; ++Index)
			{
				Slot = Waves[static_cast<size_t>(Index)].Age > Waves[static_cast<size_t>(Slot)].Age ? Index : Slot;
			}
		}
		else
		{
			++Count;
		}
		Waves[static_cast<size_t>(Slot)] = { InPosition, InDef, 0.0f };
	}

	void Tick(const float InDelta)
	{
		int Kept{ 0 };
		for (int Index = 0; Index < Count; ++Index)
		{
			FWave Wave{ Waves[static_cast<size_t>(Index)] };
			Wave.Age += InDelta;
			if (Wave.Age < Wave.Def.Life)
			{
				Waves[static_cast<size_t>(Kept++)] = Wave;
			}
		}
		Count = Kept;
	}

	int GetCount() const { return Count; }
	const FWave& Get(const int InIndex) const { return Waves[static_cast<size_t>(InIndex)]; }

private:
	std::array<FWave, MaxWaves> Waves{};
	int Count{ 0 };
};
} // namespace game::model
