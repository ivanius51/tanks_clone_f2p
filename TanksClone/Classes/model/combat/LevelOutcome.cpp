#include "model/combat/LevelOutcome.h"

namespace game::model
{
bool LevelOutcome::Finish(const bool bInWon)
{
	if (bFinished)
	{
		return false;
	}
	bFinished = true;
	bWon = bInWon;
	return true;
}

void LevelOutcome::SetLoseReason(const std::string_view InKey)
{
	LoseReason = std::string(InKey);
}
} // namespace game::model
