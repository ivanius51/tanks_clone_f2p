#include "model/ui/OutlinePath.h"

#include <algorithm>
#include <cmath>

namespace game::model
{

namespace
{
	constexpr int CornerSteps{ 8 };
	constexpr float Quarter{ 1.5707963f };
}

TArray<Vec2f> RoundedOutline(const Vec2f& InHalf, const float InRadius, const float InFraction)
{
	TArray<Vec2f> Result;
	if (InFraction <= 0.0f || InHalf.X <= 0.0f || InHalf.Y <= 0.0f)
	{
		return Result;
	}
	const float Radius{ std::clamp(InRadius, 0.0f, std::min(InHalf.X, InHalf.Y)) };
	// The top centre twice and four corners.
	constexpr std::size_t LoopSize{ 4 * (CornerSteps + 1) + 2 };
	TArray<Vec2f> Loop;
	Loop.Reserve(LoopSize);
	Result.Reserve(LoopSize);
	Loop.PushBack(Vec2f(0.0f, InHalf.Y));
	// The corners clockwise from the top right, each a quarter circle; the straight sides join them.
	const Vec2f Signs[]{ { 1.0f, 1.0f }, { 1.0f, -1.0f }, { -1.0f, -1.0f }, { -1.0f, 1.0f } };
	for (int Corner = 0; Corner < 4; ++Corner)
	{
		const Vec2f Centre(Signs[Corner].X * (InHalf.X - Radius), Signs[Corner].Y * (InHalf.Y - Radius));
		for (int Step = 0; Step <= CornerSteps; ++Step)
		{
			const float Angle{ Quarter * (1.0f - static_cast<float>(Corner) - static_cast<float>(Step) / CornerSteps) };
			Loop.PushBack(Vec2f(Centre.X + std::cos(Angle) * Radius, Centre.Y + std::sin(Angle) * Radius));
		}
	}
	Loop.PushBack(Loop[0]);

	const auto Length = [](const Vec2f& InFrom, const Vec2f& InTo)
	{ return std::hypot(InTo.X - InFrom.X, InTo.Y - InFrom.Y); };
	float Total{ 0.0f };
	for (std::size_t Index = 1; Index < Loop.Size(); ++Index)
	{
		Total += Length(Loop[Index - 1], Loop[Index]);
	}
	float Left{ Total * std::min(InFraction, 1.0f) };
	Result.PushBack(Loop[0]);
	for (std::size_t Index = 1; Index < Loop.Size() && Left > 0.0f; ++Index)
	{
		const Vec2f& From{ Loop[Index - 1] };
		const Vec2f& To{ Loop[Index] };
		const float Span{ Length(From, To) };
		const float Share{ Span > Left ? Left / Span : 1.0f };
		Result.PushBack(Vec2f(From.X + (To.X - From.X) * Share, From.Y + (To.Y - From.Y) * Share));
		Left -= Span;
	}
	return Result;
}

} // namespace game::model
