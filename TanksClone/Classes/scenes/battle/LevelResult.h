#pragma once

#include <string>

#include "cocos2d.h"

#include "model/combat/DeathPenalty.h"
#include "model/player/PlayerSlots.h"
#include "templates/TFunction.h"
#include "templates/TStoredString.h"

namespace game::model
{
struct GameSession;
}

namespace game::view::cocos
{
/** Small enough to sit inside a button's own callback together with its numbers. */
using ResultAction = TFunction<void(), 32>;

/** What the end of a level looks at; the callbacks belong to the game scene. */
struct LevelResultContext
{
	cocos2d::Node* Host{ nullptr };
	model::GameSession* Session{ nullptr };
	int LevelIndex{ 0 };
	bool bCustom{ false };
	bool bPlayback{ false };
	bool bFromEditor{ false };
	bool bPlayerHurt{ false };
	std::string CampaignId;
	int CampaignPosition{ 0 };
	std::string LoseReasonKey;
	/** The profile that played each seat; empty for a seat that got no tank. */
	FPersistentString SeatProfiles[model::MaxPlayerSlots];
	/** Seats a player still sits in at the end. */
	bool bSeated[model::MaxPlayerSlots]{};
	ResultAction Restart;
	ResultAction Leave;
	/** Empty when there is no recording to watch. */
	ResultAction Watch;
};

/** Pays out the level (coins, progress, achievements) and shows the result window. */
void ShowLevelResult(const LevelResultContext& InContext, bool bInWon);
/** The owner's damage steps; none in modes without the penalty. */
int GetDamageSteps();
model::DeathPenalty LoadDeathPenalty();
} // namespace game::view::cocos
