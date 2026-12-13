#include "services/ConfigRefs.h"
#include "services/DifficultyManager.h"

#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "services/ProfileManager.h"
#include "services/ResourceManager.h"

namespace game
{

void DifficultyManager::Init()
{
	if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::Difficulty, "difficulty"))
	{
		Book.Load(*Node);
	}
}

const model::DifficultyDef& DifficultyManager::GetCurrent() const
{
	return Book.Find(GameContext::Get<ProfileManager>().GetOwner().Difficulty);
}

void DifficultyManager::SelectNext()
{
	std::string& Difficulty{ GameContext::Get<ProfileManager>().GetOwner().Difficulty };
	Difficulty = Book.GetNextId(Difficulty);
}

const model::DifficultyBook& DifficultyManager::GetBook() const
{
	return Book;
}

} // namespace game
