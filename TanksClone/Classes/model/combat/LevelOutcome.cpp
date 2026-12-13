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

void LevelOutcome::StartResultTimer(const float InDelay)
{
	bResultPending = true;
	ResultWait = InDelay;
}

bool LevelOutcome::UpdateResultTimer(const float InDelta)
{
	if (!bResultPending)
	{
		return false;
	}
	ResultWait -= InDelta;
	if (ResultWait > 0.0f)
	{
		return false;
	}
	bResultPending = false;
	return true;
}

bool LevelOutcome::SkipResultTimer()
{
	const bool bWasPending{ bResultPending };
	bResultPending = false;
	return bWasPending;
}

void LevelOutcome::SetLoseReason(const std::string_view InKey)
{
	LoseReason = std::string(InKey);
}
} // namespace game::model
