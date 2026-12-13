#pragma once

#include <cmath>
#include <cstdint>

namespace game::model
{
/** A 2D vector of the engine-free model: positions, sizes and velocities in world units. */
struct Vec2f
{
	float X{ 0.0f };
	float Y{ 0.0f };

	constexpr Vec2f() = default;
	constexpr Vec2f(const float InX, const float InY)
		: X(InX)
		, Y(InY)
	{
	}

	static constexpr Vec2f Zero() { return { 0.0f, 0.0f }; }
	static constexpr Vec2f One() { return { 1.0f, 1.0f }; }
	static constexpr Vec2f UnitX() { return { 1.0f, 0.0f }; }
	static constexpr Vec2f UnitY() { return { 0.0f, 1.0f }; }

	constexpr Vec2f operator+(const Vec2f& InOther) const { return { X + InOther.X, Y + InOther.Y }; }
	constexpr Vec2f operator-(const Vec2f& InOther) const { return { X - InOther.X, Y - InOther.Y }; }
	constexpr Vec2f operator*(const Vec2f& InOther) const { return { X * InOther.X, Y * InOther.Y }; }
	constexpr Vec2f operator/(const Vec2f& InOther) const { return { X / InOther.X, Y / InOther.Y }; }
	constexpr Vec2f operator*(const float InScale) const { return { X * InScale, Y * InScale }; }
	constexpr Vec2f operator/(const float InScale) const { return { X / InScale, Y / InScale }; }
	constexpr Vec2f operator-() const { return { -X, -Y }; }

	constexpr Vec2f& operator+=(const Vec2f& InOther)
	{
		X += InOther.X;
		Y += InOther.Y;
		return *this;
	}
	constexpr Vec2f& operator-=(const Vec2f& InOther)
	{
		X -= InOther.X;
		Y -= InOther.Y;
		return *this;
	}
	constexpr Vec2f& operator*=(const Vec2f& InOther)
	{
		X *= InOther.X;
		Y *= InOther.Y;
		return *this;
	}
	constexpr Vec2f& operator/=(const Vec2f& InOther)
	{
		X /= InOther.X;
		Y /= InOther.Y;
		return *this;
	}
	constexpr Vec2f& operator*=(const float InScale)
	{
		X *= InScale;
		Y *= InScale;
		return *this;
	}
	constexpr Vec2f& operator/=(const float InScale)
	{
		X /= InScale;
		Y /= InScale;
		return *this;
	}

	constexpr bool operator==(const Vec2f& InOther) const { return X == InOther.X && Y == InOther.Y; }
	constexpr bool operator!=(const Vec2f& InOther) const { return !(*this == InOther); }

	constexpr float Cross(const Vec2f& InOther) const { return X * InOther.Y - Y * InOther.X; }
	constexpr float Dot(const Vec2f& InOther) const { return X * InOther.X + Y * InOther.Y; }
	constexpr float LengthSquared() const { return Dot(*this); }
	constexpr bool IsZero() const { return X == 0.0f && Y == 0.0f; }
	float Length() const { return std::sqrt(LengthSquared()); }
	float DistanceSquaredTo(const Vec2f& InOther) const { return (*this - InOther).LengthSquared(); }
	float DistanceTo(const Vec2f& InOther) const { return (*this - InOther).Length(); }

	Vec2f Normalized() const
	{
		const float CurrentLength{ Length() };
		return CurrentLength > 0.0f ? *this / CurrentLength : Vec2f::Zero();
	}

	constexpr Vec2f Perpendicular() const { return { -Y, X }; }

	static constexpr Vec2f Lerp(const Vec2f& InStart, const Vec2f& InEnd, const float InAlpha)
	{
		return InStart + (InEnd - InStart) * InAlpha;
	}

	bool IsNear(const Vec2f& InOther, const float InTolerance) const
	{
		return std::fabs(X - InOther.X) <= InTolerance && std::fabs(Y - InOther.Y) <= InTolerance;
	}
};

constexpr float Pi{ 3.14159265358979323846f };
constexpr float DegreesInHalfTurn{ 180.0f };
constexpr float ToRadians(const float InDegrees)
{
	return InDegrees * (Pi / DegreesInHalfTurn);
}
constexpr float ToDegrees(const float InRadians)
{
	return InRadians * (DegreesInHalfTurn / Pi);
}

constexpr Vec2f operator*(const float InScale, const Vec2f& InVector)
{
	return InVector * InScale;
}

/** An axis-aligned rectangle: Origin is the bottom-left corner, Y goes up (as in the world). */
struct RectF
{
	Vec2f Origin;
	Vec2f Size;

	constexpr RectF() = default;
	constexpr RectF(const Vec2f& InOrigin, const Vec2f& InSize)
		: Origin(InOrigin)
		, Size(InSize)
	{
	}
	constexpr RectF(const float InX, const float InY, const float InWidth, const float InHeight)
		: Origin(InX, InY)
		, Size(InWidth, InHeight)
	{
	}

	static constexpr RectF Zero() { return {}; }

	static constexpr RectF FromCenter(const Vec2f& InCenter, const Vec2f& InSize)
	{
		return { InCenter - InSize / 2.0f, InSize };
	}

	static constexpr RectF FromMinMax(const Vec2f& InMin, const Vec2f& InMax)
	{
		return { InMin, InMax - InMin };
	}

	constexpr float GetMinX() const { return Origin.X; }
	constexpr float GetMinY() const { return Origin.Y; }
	constexpr float GetMaxX() const { return Origin.X + Size.X; }
	constexpr float GetMaxY() const { return Origin.Y + Size.Y; }
	constexpr Vec2f GetMin() const { return Origin; }
	constexpr Vec2f GetMax() const { return Origin + Size; }
	constexpr Vec2f GetCenter() const { return Origin + Size / 2.0f; }
	constexpr Vec2f GetExtents() const { return Size / 2.0f; }
	constexpr float GetArea() const { return Size.X * Size.Y; }
	constexpr bool IsEmpty() const { return Size.X <= 0.0f || Size.Y <= 0.0f; }

	/** The same rectangle grown by InMargin on every side. */
	constexpr RectF Inflated(const float InMargin) const
	{
		return { Origin.X - InMargin, Origin.Y - InMargin, Size.X + 2.0f * InMargin, Size.Y + 2.0f * InMargin };
	}

	constexpr RectF Translated(const Vec2f& InOffset) const
	{
		return { Origin + InOffset, Size };
	}

	constexpr bool Contains(const Vec2f& InPoint) const
	{
		return InPoint.X >= GetMinX() && InPoint.X <= GetMaxX() && InPoint.Y >= GetMinY() && InPoint.Y <= GetMaxY();
	}

	constexpr bool Contains(const RectF& InOther) const
	{
		return InOther.GetMinX() >= GetMinX() && InOther.GetMaxX() <= GetMaxX()
			   && InOther.GetMinY() >= GetMinY() && InOther.GetMaxY() <= GetMaxY();
	}

	constexpr bool Intersects(const RectF& InOther) const
	{
		return GetMinX() < InOther.GetMaxX() && InOther.GetMinX() < GetMaxX()
			   && GetMinY() < InOther.GetMaxY() && InOther.GetMinY() < GetMaxY();
	}

	constexpr bool operator==(const RectF& InOther) const { return Origin == InOther.Origin && Size == InOther.Size; }
	constexpr bool operator!=(const RectF& InOther) const { return !(*this == InOther); }
};

/** An RGBA color, 0-255 per channel. */
struct Color
{
	std::uint8_t R{ 255 };
	std::uint8_t G{ 255 };
	std::uint8_t B{ 255 };
	std::uint8_t A{ 255 };

	constexpr Color() = default;
	constexpr Color(const std::uint8_t InR, const std::uint8_t InG, const std::uint8_t InB, const std::uint8_t InA = 255)
		: R(InR)
		, G(InG)
		, B(InB)
		, A(InA)
	{
	}

	static constexpr Color White() { return { 255, 255, 255, 255 }; }
	static constexpr Color Black() { return { 0, 0, 0, 255 }; }
	static constexpr Color Transparent() { return { 0, 0, 0, 0 }; }
	static constexpr Color Red() { return { 255, 0, 0, 255 }; }
	static constexpr Color Green() { return { 0, 255, 0, 255 }; }
	static constexpr Color Blue() { return { 0, 0, 255, 255 }; }
	static constexpr Color Yellow() { return { 255, 255, 0, 255 }; }
	static constexpr Color Cyan() { return { 0, 255, 255, 255 }; }
	static constexpr Color Magenta() { return { 255, 0, 255, 255 }; }
	static constexpr Color Gray() { return { 128, 128, 128, 255 }; }

	constexpr Color WithAlpha(const std::uint8_t InAlpha) const
	{
		return { R, G, B, InAlpha };
	}

	static constexpr Color Lerp(const Color& InStart, const Color& InEnd, const float InAlpha)
	{
		const auto LerpChannel = [InAlpha](const std::uint8_t InA, const std::uint8_t InB) -> std::uint8_t
		{
			return static_cast<std::uint8_t>(static_cast<float>(InA) + (static_cast<float>(InB) - static_cast<float>(InA)) * InAlpha);
		};
		return {
			LerpChannel(InStart.R, InEnd.R),
			LerpChannel(InStart.G, InEnd.G),
			LerpChannel(InStart.B, InEnd.B),
			LerpChannel(InStart.A, InEnd.A)
		};
	}

	constexpr bool operator==(const Color& InOther) const
	{
		return R == InOther.R && G == InOther.G && B == InOther.B && A == InOther.A;
	}
	constexpr bool operator!=(const Color& InOther) const { return !(*this == InOther); }
};
} // namespace game::model