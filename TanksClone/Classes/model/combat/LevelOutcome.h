#pragma once

#include <string>
#include <string_view>

namespace game::model
{
/**
 * How a level ended: whether it is over, won or lost, and (when lost) the string key of the reason. The first ending
 * counts; later ones (the base falls while the player dies) are ignored. Engine free.
 */
class LevelOutcome
{
public:
	/** True when this call ended the level; false when it was over already. */
	bool Finish(bool bInWon);
	void SetLoseReason(std::string_view InKey);

	/** Waits InDelay seconds after the ending before the result is due (Update, Skip). */
	void StartResultTimer(float InDelay);
	/** Counts the wait down; true once, when the result is due. */
	bool UpdateResultTimer(float InDelta);
	/** Makes the result due now; true when one was still waiting. */
	bool SkipResultTimer();
	bool IsResultPending() const { return bResultPending; }

	bool IsFinished() const { return bFinished; }
	bool WasWon() const { return bWon; }
	const std::string& GetLoseReason() const { return LoseReason; }
	/** The flag itself, for the parts that only read it. */
	const bool* GetFinishedFlag() const { return &bFinished; }

private:
	bool bFinished{ false };
	bool bWon{ false };
	bool bResultPending{ false };
	float ResultWait{ 0.0f };
	std::string LoseReason{ "RESULT_TANK_LOST" };
};
} // namespace game::model
