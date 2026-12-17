#include "model/combat/ShellFlight.h"

namespace game::model
{

bool ShellFlight::AdvanceAge(const float InDelta)
{
	Age += InDelta;
	return Lifetime > 0.0f && Age >= Lifetime;
}

} // namespace game::model
