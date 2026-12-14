#include "model/ui/GradientMesh.h"

#include <algorithm>

#include "model/ui/OutlinePath.h"

namespace game::model
{

namespace
{
	// The part of a convex polygon where InSide(point) <= 0.
	template <typename TSide>
	TArray<Vec2f> Cut(const TArray<Vec2f>& InShape, const TSide& InSide)
	{
		TArray<Vec2f> Result;
		Result.Reserve(InShape.Size() + 2);
		for (std::size_t Index = 0; Index < InShape.Size(); ++Index)
		{
			const Vec2f& From{ InShape[Index] };
			const Vec2f& To{ InShape[(Index + 1) % InShape.Size()] };
			const float Here{ InSide(From) };
			const float There{ InSide(To) };
			if (Here <= 0.0f)
			{
				Result.PushBack(From);
			}
			if ((Here < 0.0f && There > 0.0f) || (Here > 0.0f && There < 0.0f))
			{
				const float Share{ Here / (Here - There) };
				Result.PushBack(Vec2f(From.X + (To.X - From.X) * Share, From.Y + (To.Y - From.Y) * Share));
			}
		}
		return Result;
	}
}

TArray<MeshVertex> BuildGradientRect(const Vec2f& InHalf, const float InRadius, const Gradient& InGradient)
{
	TArray<MeshVertex> Result;
	const TArray<Vec2f> Shape{ RoundedOutline(InHalf, InRadius, 1.0f) };
	if (Shape.IsEmpty() || !InGradient.IsSet())
	{
		return Result;
	}
	const bool bVertical{ InGradient.Direction == GradientDirection::Vertical };
	// 0 at the first stop (top or left), 1 at the last.
	const auto PositionOf = [&](const Vec2f& InPoint)
	{ return bVertical ? (InHalf.Y - InPoint.Y) / (2.0f * InHalf.Y) : (InPoint.X + InHalf.X) / (2.0f * InHalf.X); };
	const int Bands{ InGradient.Count - 1 };
	Result.Reserve(static_cast<std::size_t>(Bands) * Shape.Size() * 3);
	for (int Band = 0; Band < Bands; ++Band)
	{
		const float From{ static_cast<float>(Band) / static_cast<float>(Bands) };
		const float To{ static_cast<float>(Band + 1) / static_cast<float>(Bands) };
		const TArray<Vec2f> Below{ Cut(Shape, [&](const Vec2f& InPoint)
			{ return From - PositionOf(InPoint); }) };
		const TArray<Vec2f> Part{ Cut(Below, [&](const Vec2f& InPoint)
			{ return PositionOf(InPoint) - To; }) };
		for (std::size_t Index = 2; Index < Part.Size(); ++Index)
		{
			for (const Vec2f& Point : { Part[0], Part[Index - 1], Part[Index] })
			{
				Result.PushBack({ Point, InGradient.Sample(PositionOf(Point)) });
			}
		}
	}
	return Result;
}

} // namespace game::model
