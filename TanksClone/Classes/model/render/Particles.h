#pragma once

#include <array>
#include <cstdint>

#include "model/base/ConfigNode.h"
#include "model/base/MathTypes.h"
#include "templates/TContainers.h"

namespace game::model
{
class Random;
}

namespace game::model
{
enum class EParticleShape : std::uint8_t
{
	Dot,
	/** A tumbling chunk with a shadow under it. */
	Shard,
	/** A line along the way it moves: sparks, rain, blown sand. */
	Streak,
	/** A soft cloud that grows as it fades. */
	Puff
};

/** A pair of numbers a particle takes a value between. */
struct ParticleRange
{
	float Min{ 0.0f };
	float Max{ 0.0f };
};

/** One kind of particle of a burst or of the weather, read from JSON. Lengths are in tiles, times in seconds. */
struct ParticleDef
{
	static constexpr int MaxColors = 4;

	EParticleShape Shape{ EParticleShape::Dot };
	int Count{ 1 };
	std::array<Color, MaxColors> Colors{ Color(255, 255, 255) };
	int ColorCount{ 1 };
	float Opacity{ 1.0f };
	ParticleRange Size{ 0.05f, 0.08f };
	ParticleRange Life{ 0.4f, 0.8f };
	/** Speed over the ground. */
	ParticleRange Speed;
	/** Height above the ground at birth, and speed upwards. */
	ParticleRange Height;
	ParticleRange Rise;
	/** Pull towards the ground; zero keeps the height speed. */
	float Gravity{ 0.0f };
	/** How much of the ground speed is lost each second. */
	float Drag{ 0.0f };
	/** Share of the fall speed kept when it hits the ground. */
	float Bounce{ 0.0f };
	/** Half angle around the shot's way back, in degrees; 180 flies every way. */
	float SpreadDeg{ 180.0f };
	/** Size gained over the life, as a share of the birth size. */
	float Grow{ 0.0f };
	/** Stays flat on the ground under the tanks: scorch marks. */
	bool bGround{ false };

	static ParticleDef FromNode(const IConfigNode& InNode);
};

struct Particle
{
	Vec2f Position;
	Vec2f Velocity;
	float Height{ 0.0f };
	float Rise{ 0.0f };
	float Gravity{ 0.0f };
	float Drag{ 0.0f };
	float Bounce{ 0.0f };
	float Sway{ 0.0f };
	float Size{ 0.0f };
	float Grow{ 0.0f };
	float Angle{ 0.0f };
	float Spin{ 0.0f };
	float Age{ 0.0f };
	float Life{ 1.0f };
	/** Seconds it lies on the ground after landing before it is gone; negative means its life alone ends it. */
	float Linger{ -1.0f };
	float Opacity{ 1.0f };
	Color Tint;
	EParticleShape Shape{ EParticleShape::Dot };
	bool bGround{ false };
	bool bLanded{ false };

	float GetSize() const { return Size * (1.0f + Grow * Age / Life); }
	/** Opacity now: whole, then fading over the last part of the life. */
	float GetAlpha() const;
};

/** The particles alive now, in a fixed room: when it is full new ones are dropped. */
class ParticleField
{
public:
	static constexpr std::size_t Capacity = 1400;

	ParticleField() { Items.Reserve(Capacity); }

	void Add(const Particle& InParticle);
	/** InBack is the unit way debris flies (against the shot), zero for every way; InUnit is the length of a tile. */
	void Burst(const ParticleDef& InDef, const Vec2f& InPosition, const Vec2f& InBack, float InUnit, Random& InRandom);
	void Tick(float InDelta);
	void Clear() { Items.Clear(); }

	const TArray<Particle>& GetItems() const { return Items; }

private:
	TArray<Particle> Items;
};
} // namespace game::model
