#include "scenes/battle/LevelResult.h"

#include <algorithm>
#include <cmath>

#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "model/editor/CustomLibrary.h"
#include "scenes/GameScene.h"
#include "scenes/SceneUtils.h"
#include "scenes/UpgradesScene.h"
#include "scenes/battle/BattleCommon.h"
#include "services/AchievementManager.h"
#include "services/AudioManager.h"
#include "services/ConfigRefs.h"
#include "services/ProfileManager.h"
#include "services/TankCondition.h"
#include "templates/TStoredString.h"
#include "ui/Widgets.h"

namespace game::view::cocos
{
namespace
{
	constexpr int WinCoinsPerLevel{ 50 };

	/** One line for each player, when more than one played. */
	std::string DescribeSeats(const LevelResultContext& InContext, const model::RunPayout& InPayout)
	{
		std::string Result;
		int Players{ 0 };
		for (std::size_t Seat = 0; Seat < model::MaxPlayerSlots; ++Seat)
		{
			const PlayerProfile* const Profile{ GameContext::Get<ProfileManager>().Find(InContext.SeatProfiles[Seat].View()) };
			if (!Profile)
			{
				continue;
			}
			++Players;
			const model::SeatTotals& Totals{ InContext.Session->Seats[Seat] };
			Result += "\n" + Profile->Name + ":  " + std::to_string(Totals.Kills) + " / " + std::to_string(Totals.Score);
			if (!InContext.bCustom)
			{
				Result += " / " + std::to_string(InPayout.Coins[Seat]);
			}
		}
		if (Players < 2)
		{
			return std::string();
		}
		return "\n\n" + Text(InContext.bCustom ? "RESULT_SEAT_COLUMNS_CUSTOM" : "RESULT_SEAT_COLUMNS") + Result;
	}
}

int GetDamageSteps()
{
	if (!CurrentDifficulty().bDeathPenalty)
	{
		return 0;
	}
	return GameContext::Get<ProfileManager>().GetOwner().DamageSteps;
}

model::DeathPenalty LoadDeathPenalty()
{
	model::DeathPenalty Penalty;
	if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::DeathPenalty, "death_penalty"))
	{
		Penalty.Load(*Node);
	}
	return Penalty;
}

void ShowLevelResult(const LevelResultContext& InContext, const bool bInWon)
{
	model::GameSession& Session{ *InContext.Session };
	const bool bCampaign{ !InContext.CampaignId.empty() };
	const int LevelIndex{ InContext.LevelIndex };
	if (InContext.bPlayback)
	{
		// Nothing is earned or saved by watching.
		TArray<widgets::Overlay::ButtonSpec> Buttons;
		Buttons.PushBack({ Text("RESULT_RETRY"), InContext.Restart });
		Buttons.PushBack({ Text("PAUSE_MENU"), InContext.Leave });
		InContext.Host->addChild(widgets::Overlay::create(Text("REPLAY_TITLE"), "", Buttons), ZOverlay);
		return;
	}
	TArray<std::string> NewAchievements;
	bool bCampaignHasNext{ false };
	if (bCampaign)
	{
		ports::IStorage& Storage{ GameContext::Get().GetStorage() };
		model::CustomLibrary Library;
		Library.Load(Storage);
		if (bInWon)
		{
			Session.Coins += ScaleCoins(WinCoinsPerLevel * (InContext.CampaignPosition + 1));
			Library.RecordWin(InContext.CampaignId, InContext.CampaignPosition, Session.Coins);
			Library.Save(Storage);
		}
		const model::CampaignDef* const Found = Library.FindCampaign(InContext.CampaignId);
		bCampaignHasNext = bInWon && Found && InContext.CampaignPosition + 1 < static_cast<int>(Found->LevelIds.Size());
	}
	model::RunPayout Payout;
	// Coins and progress are earned only in the real levels.
	if (!InContext.bCustom)
	{
		auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
		const int CompletionCoins{ bInWon ? ScaleCoins(WinCoinsPerLevel * (LevelIndex + 1)) : 0 };
		Session.Coins += CompletionCoins;
		if (bInWon)
		{
			CurrentProfile.LevelsCompleted = std::max(CurrentProfile.LevelsCompleted, LevelIndex + 1);
		}
		Payout = model::RunPayout::Split(Session, CompletionCoins, InContext.bSeated);
		GameContext::Get<ProfileManager>().PayRun(InContext.SeatProfiles, Payout);
		// the score is the team's: everybody who played takes it as their own
		for (const FPersistentString& SeatProfile : InContext.SeatProfiles)
		{
			GameContext::Get<ProfileManager>().RecordScore(SeatProfile.View(), CurrentDifficulty().Id, Session.Score);
		}
		AchievementManager& Achievements{ GameContext::Get<AchievementManager>() };
		for (const auto& Count : { std::make_pair(counters::Kills, Session.Kills), std::make_pair(counters::LevelsWon, bInWon ? 1 : 0),
				 std::make_pair(counters::PerfectLevels, bInWon && !InContext.bPlayerHurt ? 1 : 0), std::make_pair(counters::CoinsEarned, Session.Coins) })
		{
			for (const std::string& Id : Achievements.AddToCounter(Count.first, Count.second))
			{
				const model::AchievementDef* const Reached = Achievements.GetBook().Find(Id);
				NewAchievements.PushBack(Text(Reached ? Reached->NameKey : Id));
			}
		}
		GameContext::Get<ProfileManager>().Save();
	}

	GameContext::Get<AudioManager>().Play(bInWon ? ids::sounds::LevelComplete : ids::sounds::GameOver);

	std::string Message{ bInWon ? "" : Text(InContext.LoseReasonKey) + "\n" };
	Message += Text("RESULT_KILLS") + ": " + std::to_string(Session.Defeated) + "/" + std::to_string(Session.TotalEnemies)
			   + "\n" + Text("RESULT_SCORE") + ": " + std::to_string(Session.Score);
	if (!InContext.bCustom || (bCampaign && bInWon))
	{
		Message += "\n" + Text("RESULT_COINS") + ": " + std::to_string(Session.Coins);
	}
	Message += DescribeSeats(InContext, Payout);
	for (const std::string& Achievement : NewAchievements)
	{
		Message += "\n" + Text("RESULT_ACHIEVEMENT") + ": " + Achievement;
	}
	const int Deaths{ InContext.bCustom ? 0 : GetDamageSteps() };
	const model::DeathPenalty Penalty{ LoadDeathPenalty() };
	const int RepairCost{ Penalty.GetRepairCost(Deaths) };
	const bool bCanRepair{ Deaths > 0 && GameContext::Get<ProfileManager>().GetOwner().Coins >= RepairCost };
	if (Deaths > 0)
	{
		Message += "\n\n" + Text("RESULT_DAMAGED") + ": " + std::to_string(static_cast<int>(std::lround(Penalty.GetHealthShare(Deaths) * 100))) + "%"
				   + "\n" + Text("RESULT_REPAIR_COST") + ": " + std::to_string(RepairCost);
	}

	const bool bHasNext{ bCampaign ? bCampaignHasNext : (!InContext.bCustom && bInWon && LevelIndex + 1 < LevelLoader::GetBuiltinCount()) };
	if ((!InContext.bCustom || bCampaign) && bInWon && !bHasNext)
	{
		Message += "\n\n" + Text("RESULT_ALL_DONE");
	}

	TArray<widgets::Overlay::ButtonSpec> CurrentButtons;
	if (bCanRepair)
	{
		CurrentButtons.PushBack({ Text("RESULT_REPAIR") + "  " + std::to_string(RepairCost), [Restart = InContext.Restart]()
			{
				if (TankCondition::ForProfile(GameContext::Get<ProfileManager>().GetOwner().Id.View()).Repair())
				{
					Restart();
				}
			} });
	}
	if (bHasNext)
	{
		const int CurrentNext{ LevelIndex + 1 };
		const FPersistentString CampaignId{ FPersistentString::Find(InContext.CampaignId) };
		const int NextPosition{ InContext.CampaignPosition + 1 };
		CurrentButtons.PushBack({ Text("RESULT_NEXT"), [CurrentNext, CampaignId, NextPosition]()
			{
				SwitchScene(CampaignId.IsEmpty() ? GameScene::CreateScene(CurrentNext) : GameScene::CreateCampaignScene(CampaignId, NextPosition));
			} });
	}
	else
	{
		CurrentButtons.PushBack({ Text("RESULT_RETRY"), InContext.Restart });
	}
	if (InContext.Watch)
	{
		CurrentButtons.PushBack({ Text("RESULT_WATCH"), InContext.Watch });
	}
	if (!InContext.bCustom)
	{
		CurrentButtons.PushBack({ Text("RESULT_UPGRADES"), []()
			{
				SwitchScene(UpgradesScene::CreateScene());
			} });
	}
	CurrentButtons.PushBack({ Text(InContext.bFromEditor ? "EDITOR_TITLE" : "PAUSE_MENU"), InContext.Leave });

	InContext.Host->addChild(widgets::Overlay::create(Text(bInWon ? "RESULT_WIN" : "RESULT_LOSE"), Message, CurrentButtons), ZOverlay);
}
} // namespace game::view::cocos
