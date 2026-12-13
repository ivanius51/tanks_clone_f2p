#include "model/combat/MovableObject.h"

#include <cmath>

namespace game::model
{
void MovableObject::SetDirectionFromAngle(const float InAngleDegrees)
{
	const float Radians{ InAngleDegrees * 3.14159265358979f / 180.0f };
	Direction = Vec2f(std::sin(Radians), std::cos(Radians));
}

Vec2f MovableObject::GetStepFrom(const Vec2f& InPosition, const float InDelta) const
{
	return InPosition + Direction * (MoveSpeed * InDelta);
}
} // namespace game::model
