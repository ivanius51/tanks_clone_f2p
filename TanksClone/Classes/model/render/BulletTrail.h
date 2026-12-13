#pragma once

#include <cmath>

#include "model/base/MathTypes.h"
#include "templates/TContainers.h"

namespace game::model
{
/** The last stretch of a bullet's way, newest point first; it follows bends such as ricochets. */
class BulletTrail
{
public:
	/** A step longer than InMaxJump is another bullet in a reused object, so the trail starts over. */
	void Add(const Vec2f& InPosition, const float InMaxLength, const float InMaxJump)
	{
		if (!Points.IsEmpty())
		{
			const float Step{ Distance(Points[0], InPosition) };
			if (Step > InMaxJump)
			{
				Points.Clear();
			}
			else if (Step < 0.5f)
			{
				return;
			}
		}
		Points.Insert(Points.begin(), InPosition);
		float Left{ InMaxLength };
		for (size_t Index = 1; Index < Points.Size(); ++Index)
		{
			const float Length{ Distance(Points[Index - 1], Points[Index]) };
			if (Length >= Left)
			{
				const float Share{ Left / Length };
				const Vec2f From{ Points[Index - 1] };
				Points[Index] = Vec2f(From.X + (Points[Index].X - From.X) * Share, From.Y + (Points[Index].Y - From.Y) * Share);
				Points.Erase(Points.begin() + Index + 1, Points.end());
				return;
			}
			Left -= Length;
		}
	}

	const TArray<Vec2f>& GetPoints() const { return Points; }

private:
	static float Distance(const Vec2f& InA, const Vec2f& InB)
	{
		return std::hypot(InB.X - InA.X, InB.Y - InA.Y);
	}

	TArray<Vec2f> Points;
};
} // namespace game::model
