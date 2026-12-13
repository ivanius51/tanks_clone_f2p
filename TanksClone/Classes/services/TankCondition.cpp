#include "services/TankCondition.h"

#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "services/ConfigRefs.h"
#include "services/DifficultyManager.h"
#include "services/ProfileManager.h"

namespace game
{

TankCondition::TankCondition(std::string InProfileId, const int InDeaths, const model::DeathPenalty& InPenalty)
	: ProfileId(std::move(InProfileId))
	, Deaths(InDeaths)
	, Penalty(InPenalty)
{
}

model::DeathPenalty TankCondition::LoadPenalty()
{
	model::DeathPenalty Result;
	if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::DeathPenalty, "death_penalty"))
	{
		Result.Load(*Node);
	}
	return Result;
}

TankCondition TankCondition::ForProfile(const std::string_view InProfileId)
{
	const ProfileManager& Profiles{ GameContext::Get<ProfileManager>() };
	const PlayerProfile* const Profile = Profiles.Find(InProfileId);
	const int Deaths{ GameContext::Get<DifficultyManager>().GetCurrent().bDeathPenalty && Profile ? Profile->DamageSteps : 0 };
	return TankCondition(std::string(InProfileId), Deaths, LoadPenalty());
}

bool TankCondition::IsDamaged() const
{
	return Deaths > 0;
}

int TankCondition::GetDeaths() const
{
	return Deaths;
}

float TankCondition::GetHealthShare() const
{
	return Penalty.GetHealthShare(Deaths);
}

float TankCondition::GetAmmoShare() const
{
	return Penalty.GetAmmoShare(Deaths);
}

int TankCondition::GetRepairCost() const
{
	return Penalty.GetRepairCost(Deaths);
}

bool TankCondition::CanAffordRepair() const
{
	const PlayerProfile* const Profile{ GameContext::Get<ProfileManager>().Find(ProfileId) };
	return IsDamaged() && Profile && Profile->Coins >= GetRepairCost();
}

bool TankCondition::Repair()
{
	if (!CanAffordRepair())
	{
		return false;
	}
	ProfileManager& Profiles{ GameContext::Get<ProfileManager>() };
	PlayerProfile* const Profile = Profiles.Find(ProfileId);
	if (!Profile)
	{
		return false;
	}
	Profile->Coins -= GetRepairCost();
	Profile->DamageSteps = 0;
	Profiles.Save();
	Deaths = 0;
	return true;
}

} // namespace game
