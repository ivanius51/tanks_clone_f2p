#include "model/render/WidgetLayout.h"
#include "templates/TContainers.h"

#include <algorithm>
#include <cmath>

namespace game::model
{

bool EnumFromName(const std::string_view InName, LayoutKind& OutKind)
{
	if (InName == "stack")
	{
		OutKind = LayoutKind::Stack;
		return true;
	}
	if (InName == "row")
	{
		OutKind = LayoutKind::Row;
		return true;
	}
	if (InName == "column")
	{
		OutKind = LayoutKind::Column;
		return true;
	}
	if (InName == "anchor")
	{
		OutKind = LayoutKind::Anchor;
		return true;
	}
	if (InName == "grid")
	{
		OutKind = LayoutKind::Grid;
		return true;
	}
	return false;
}

bool EnumFromName(const std::string_view InName, LayoutAlign& OutAlign)
{
	if (InName == "start")
	{
		OutAlign = LayoutAlign::Start;
		return true;
	}
	if (InName == "center")
	{
		OutAlign = LayoutAlign::Center;
		return true;
	}
	if (InName == "end")
	{
		OutAlign = LayoutAlign::End;
		return true;
	}
	return false;
}

namespace widget_layout
{

	namespace
	{
		// The start of a block of InContent inside InInner, as an offset from the inner centre-line (centre of the block).
		float AlignedCenter(const LayoutAlign InAlign, const float InInner, const float InContent)
		{
			switch (InAlign)
			{
			case LayoutAlign::Start:
				return -(InInner - InContent) / 2.0f;
			case LayoutAlign::End:
				return (InInner - InContent) / 2.0f;
			default:
				return 0.0f;
			}
		}

		Vec2f GridCell(const TArray<LayoutChild>& InChildren)
		{
			Vec2f Cell;
			for (const LayoutChild& Child : InChildren)
			{
				if (!Child.bFill && !Child.bHidden)
				{
					Cell.X = std::max(Cell.X, Child.Size.X);
					Cell.Y = std::max(Cell.Y, Child.Size.Y);
				}
			}
			return Cell;
		}

		int ColumnCount(const LayoutRules& InRules, const Vec2f& InCell)
		{
			if (InRules.Columns > 0)
			{
				return InRules.Columns;
			}
			if (InRules.FixedSize.X <= 0.0f || InCell.X <= 0.0f)
			{
				return 1;
			}
			const float Room{ InRules.FixedSize.X - InRules.Padding.X * 2.0f + InRules.Gap };
			return std::max(1, static_cast<int>(Room / (InCell.X + InRules.Gap)));
		}

		Vec2f MeasureGrid(const LayoutRules& InRules, const TArray<LayoutChild>& InChildren)
		{
			const int Shown = static_cast<int>(std::count_if(InChildren.begin(), InChildren.end(), [](const LayoutChild& InChild)
				{ return !InChild.bFill && !InChild.bHidden; }));
			const Vec2f Cell{ GridCell(InChildren) };
			const int Columns{ ColumnCount(InRules, Cell) };
			const int Rows{ (Shown + Columns - 1) / Columns };
			const int Across{ std::min(Shown, Columns) };
			return Vec2f(Cell.X * static_cast<float>(Across) + InRules.Gap * static_cast<float>(std::max(Across - 1, 0)),
				Cell.Y * static_cast<float>(Rows) + InRules.Gap * static_cast<float>(std::max(Rows - 1, 0)));
		}

		void ArrangeGrid(const LayoutRules& InRules, const Vec2f& InInner, TArray<LayoutChild>& InOutChildren)
		{
			const Vec2f Cell{ GridCell(InOutChildren) };
			const Vec2f Content{ MeasureGrid(InRules, InOutChildren) };
			const int Columns{ ColumnCount(InRules, Cell) };
			const Vec2f First(AlignedCenter(InRules.MainAlign, InInner.X, Content.X) - Content.X / 2.0f + Cell.X / 2.0f,
				-AlignedCenter(InRules.CrossAlign, InInner.Y, Content.Y) + Content.Y / 2.0f - Cell.Y / 2.0f);
			int Index{ 0 };
			for (LayoutChild& Child : InOutChildren)
			{
				if (Child.bHidden || Child.bFill)
				{
					continue;
				}
				const float Column{ static_cast<float>(Index % Columns) };
				const float Row{ static_cast<float>(Index / Columns) };
				Child.Position = Vec2f(First.X + Column * (Cell.X + InRules.Gap), First.Y - Row * (Cell.Y + InRules.Gap)) + Child.Offset;
				++Index;
			}
		}

		Vec2f MeasureContent(const LayoutRules& InRules, const TArray<LayoutChild>& InChildren)
		{
			if (InRules.Kind == LayoutKind::Grid)
			{
				return MeasureGrid(InRules, InChildren);
			}
			Vec2f Content;
			int Counted{ 0 };
			for (const LayoutChild& Child : InChildren)
			{
				if (Child.bFill || Child.bHidden)
				{
					continue;
				}
				++Counted;
				switch (InRules.Kind)
				{
				case LayoutKind::Row:
					Content.X += Child.Size.X;
					Content.Y = std::max(Content.Y, Child.Size.Y);
					break;
				case LayoutKind::Column:
					Content.Y += Child.Size.Y;
					Content.X = std::max(Content.X, Child.Size.X);
					break;
				default:
					Content.X = std::max(Content.X, std::abs(Child.Offset.X) * 2.0f + Child.Size.X);
					Content.Y = std::max(Content.Y, std::abs(Child.Offset.Y) * 2.0f + Child.Size.Y);
					break;
				}
			}
			if (Counted > 1)
			{
				const float Gaps{ InRules.Gap * static_cast<float>(Counted - 1) };
				if (InRules.Kind == LayoutKind::Row)
				{
					Content.X += Gaps;
				}
				else if (InRules.Kind == LayoutKind::Column)
				{
					Content.Y += Gaps;
				}
			}
			return Content;
		}
	}

	namespace
	{
		// Gives the main-axis room left over to the children that grow, and widens stretching children on the cross axis.
		void GrowAndStretch(const LayoutRules& InRules, const Vec2f& InInner, TArray<LayoutChild>& InOutChildren)
		{
			const bool bRow{ InRules.Kind == LayoutKind::Row };
			float GrowSum{ 0.0f };
			for (const LayoutChild& Child : InOutChildren)
			{
				GrowSum += Child.bHidden || Child.bFill ? 0.0f : Child.Grow;
			}
			if (bRow && InRules.bEqualChildren)
			{
				const auto Shown = std::count_if(InOutChildren.begin(), InOutChildren.end(), [](const LayoutChild& InChild)
					{ return !InChild.bHidden && !InChild.bFill; });
				const float Share{ Shown > 0 ? std::max(InInner.X - InRules.Gap * static_cast<float>(Shown - 1), 0.0f) / static_cast<float>(Shown) : 0.0f };
				for (LayoutChild& Child : InOutChildren)
				{
					Child.Size.X = Child.bHidden || Child.bFill ? Child.Size.X : Share;
				}
			}
			const Vec2f Measured{ MeasureContent(InRules, InOutChildren) };
			const float Left{ bRow ? InInner.X - Measured.X : InInner.Y - Measured.Y };
			for (LayoutChild& Child : InOutChildren)
			{
				if (Child.bHidden || Child.bFill)
				{
					continue;
				}
				if (GrowSum > 0.0f && Left > 0.0f && Child.Grow > 0.0f)
				{
					(bRow ? Child.Size.X : Child.Size.Y) += Left * Child.Grow / GrowSum;
				}
				if (Child.bStretch)
				{
					(bRow ? Child.Size.Y : Child.Size.X) = std::max(bRow ? InInner.Y : InInner.X, 0.0f);
				}
			}
		}
	}

	Vec2f Arrange(const LayoutRules& InRules, TArray<LayoutChild>& InOutChildren)
	{
		Vec2f Content{ MeasureContent(InRules, InOutChildren) };
		Vec2f Size(InRules.FixedSize.X > 0.0f ? InRules.FixedSize.X : Content.X + InRules.Padding.X * 2.0f,
			InRules.FixedSize.Y > 0.0f ? InRules.FixedSize.Y : Content.Y + InRules.Padding.Y * 2.0f);
		Size.X = std::max(Size.X, InRules.MinSize.X);
		Size.Y = std::max(Size.Y, InRules.MinSize.Y);
		const Vec2f Inner(std::max(Size.X - InRules.Padding.X * 2.0f, 0.0f), std::max(Size.Y - InRules.Padding.Y * 2.0f, 0.0f));

		if (InRules.Kind == LayoutKind::Row || InRules.Kind == LayoutKind::Column)
		{
			GrowAndStretch(InRules, Inner, InOutChildren);
			Content = MeasureContent(InRules, InOutChildren);
		}
		else if (InRules.Kind == LayoutKind::Grid)
		{
			ArrangeGrid(InRules, Inner, InOutChildren);
		}

		float Cursor{ 0.0f };
		if (InRules.Kind == LayoutKind::Row)
		{
			Cursor = -Content.X / 2.0f + AlignedCenter(InRules.MainAlign, Inner.X, Content.X);
		}
		else if (InRules.Kind == LayoutKind::Column)
		{
			Cursor = Content.Y / 2.0f - AlignedCenter(InRules.MainAlign, Inner.Y, Content.Y);
		}

		for (LayoutChild& Child : InOutChildren)
		{
			if (Child.bHidden)
			{
				continue;
			}
			if (Child.bFill)
			{
				Child.Size = Size;
				Child.Position = Child.Offset;
				continue;
			}
			if (InRules.Kind == LayoutKind::Grid)
			{
				continue;
			}
			if (InRules.Kind == LayoutKind::Anchor || InRules.Kind == LayoutKind::Stack)
			{
				Child.Size.X = Child.bFillX ? Inner.X : Child.Size.X;
				Child.Size.Y = Child.bFillY ? Inner.Y : Child.Size.Y;
			}
			const LayoutAlign Cross{ Child.bHasAlign ? Child.Align : InRules.CrossAlign };
			switch (InRules.Kind)
			{
			case LayoutKind::Row:
				Child.Position = Vec2f(Cursor + Child.Size.X / 2.0f, -AlignedCenter(Cross, Inner.Y, Child.Size.Y)) + Child.Offset;
				Cursor += Child.Size.X + InRules.Gap;
				break;
			case LayoutKind::Column:
				Child.Position = Vec2f(AlignedCenter(Cross, Inner.X, Child.Size.X), Cursor - Child.Size.Y / 2.0f) + Child.Offset;
				Cursor -= Child.Size.Y + InRules.Gap;
				break;
			case LayoutKind::Anchor:
			{
				const Vec2f Point((Child.Anchor.X - 0.5f) * Inner.X, (Child.Anchor.Y - 0.5f) * Inner.Y);
				const Vec2f PivotPoint{ Child.bHasPivot ? Child.Pivot : Child.Anchor };
				const Vec2f Pivot((PivotPoint.X - 0.5f) * Child.Size.X, (PivotPoint.Y - 0.5f) * Child.Size.Y);
				Child.Position = Point - Pivot + Child.Offset;
				break;
			}
			default:
				Child.Position = Child.Offset;
				break;
			}
		}
		return Size;
	}

	float FitFactor(const float InAvailable, const float InFixed, const float InScalable, const float InMinFactor)
	{
		if (InScalable <= 0.0f || InFixed + InScalable <= InAvailable)
		{
			return 1.0f;
		}
		return std::clamp((InAvailable - InFixed) / InScalable, InMinFactor, 1.0f);
	}

} // namespace widget_layout

} // namespace game::model
