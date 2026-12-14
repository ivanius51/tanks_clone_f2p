#include "model/ui/NavScore.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace game::model
{

namespace
{
	// How far apart two spans are on one axis; 0 when they overlap.
	float SpanDistance(const float InLow, const float InHigh, const float InOtherLow, const float InOtherHigh)
	{
		if (InHigh < InOtherLow)
		{
			return InHigh - InOtherLow;
		}
		return InOtherHigh < InLow ? InLow - InOtherHigh : 0.0f;
	}
}

int FindNeighbour(const RectF& InCurrent, const TArray<RectF>& InItems, const NavDirection InDirection)
{
	const bool bVertical{ InDirection == NavDirection::Up || InDirection == NavDirection::Down };
	const float Sign{ InDirection == NavDirection::Up || InDirection == NavDirection::Right ? 1.0f : -1.0f };
	const Vec2f Centre{ InCurrent.Origin.X + InCurrent.Size.X / 2.0f, InCurrent.Origin.Y + InCurrent.Size.Y / 2.0f };
	int Best{ -1 };
	// Items in the pressed direction's quadrant always beat the diagonal ones.
	bool bBestInQuadrant{ false };
	float BestBox{ std::numeric_limits<float>::max() };
	float BestCentre{ std::numeric_limits<float>::max() };
	for (std::size_t Index = 0; Index < InItems.Size(); ++Index)
	{
		const RectF& Item{ InItems[Index] };
		const float DeltaX{ Item.Origin.X + Item.Size.X / 2.0f - Centre.X };
		const float DeltaY{ Item.Origin.Y + Item.Size.Y / 2.0f - Centre.Y };
		if ((bVertical ? DeltaY : DeltaX) * Sign <= 0.0f)
		{
			continue;
		}
		float BoxX{ SpanDistance(Item.Origin.X, Item.Origin.X + Item.Size.X, InCurrent.Origin.X, InCurrent.Origin.X + InCurrent.Size.X) };
		// The spans are narrowed vertically, so rows that touch still count as apart.
		const float BoxY{ SpanDistance(Item.Origin.Y + Item.Size.Y * 0.2f, Item.Origin.Y + Item.Size.Y * 0.8f, InCurrent.Origin.Y + InCurrent.Size.Y * 0.2f,
			InCurrent.Origin.Y + InCurrent.Size.Y * 0.8f) };
		// Up and down stay in the column; left and right only go to what is really beside, never above or below.
		if (bVertical != (BoxX == 0.0f))
		{
			continue;
		}
		if (BoxX != 0.0f && BoxY != 0.0f)
		{
			BoxX = BoxX / 1000.0f + (BoxX > 0.0f ? 1.0f : -1.0f);
		}
		const bool bApart{ BoxX != 0.0f || BoxY != 0.0f };
		const float AxisX{ bApart ? BoxX : DeltaX };
		const float AxisY{ bApart ? BoxY : DeltaY };
		const bool bInQuadrant{ bVertical || std::abs(AxisX) > std::abs(AxisY) };
		const float Box{ std::abs(BoxX) + std::abs(BoxY) };
		const float Between{ std::abs(DeltaX) + std::abs(DeltaY) };
		const bool bCloser{ Box < BestBox || (Box == BestBox && Between < BestCentre) };
		if ((bInQuadrant && !bBestInQuadrant) || (bInQuadrant == bBestInQuadrant && bCloser))
		{
			Best = static_cast<int>(Index);
			bBestInQuadrant = bInQuadrant;
			BestBox = Box;
			BestCentre = Between;
		}
	}
	return Best;
}

} // namespace game::model
