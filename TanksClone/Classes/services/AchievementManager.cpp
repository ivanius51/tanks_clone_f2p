#include "services/AchievementManager.h"

#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "services/ConfigRefs.h"
#include "services/ProfileManager.h"
#include "services/ResourceManager.h"
#include "templates/TContainers.h"

namespace game
{

void AchievementManager::Init()
{
	if (const model::IConfigNode* const List = config_refs::FindChild(ids::configs::Achievements, "achievements"))
	{
		Book.Load(*List);
	}
}

TArray<std::string> AchievementManager::AddToCounter(const std::string_view InCounter, const int InAmount)
{
	PlayerProfile& Profile{ GameContext::Get<ProfileManager>().GetOwner() };
	Profile.Counters[std::string(InCounter)] += InAmount;
	const TArray<std::string> Reached{ Book.FindReached(Profile.Counters, Profile.Achievements) };
	for (const std::string& Id : Reached)
	{
		Profile.Achievements.Insert(Id);
	}
	return Reached;
}

bool AchievementManager::IsUnlocked(const std::string& InId) const
{
	return GameContext::Get<ProfileManager>().GetOwner().Achievements.Contains(InId);
}

const model::AchievementBook& AchievementManager::GetBook() const
{
	return Book;
}

} // namespace game
