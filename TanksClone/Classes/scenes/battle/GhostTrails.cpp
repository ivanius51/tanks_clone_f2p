#include "scenes/battle/GhostTrails.h"

#include "core/GameConstants.h"
#include "game/objects/Vehicle.h"
#include "game/replay/ReplaySession.h"
#include "scenes/battle/BattleCommon.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
namespace
{
	/** Earlier attempts at one level, kept while the game runs. */
	struct GhostBook
	{
		std::string Level;
		TArray<model::GhostTrack> Attempts;
	};
	GhostBook GGhosts;
	constexpr std::size_t MaxGhosts{ 12 };
}

void GhostTrails::Store(const ReplaySession* const InReplay)
{
	if (!InReplay || InReplay->IsPlayback() || Ghost.IsEmpty())
	{
		return;
	}
	const std::string& Key{ InReplay->GetPreconditions().Level };
	if (GGhosts.Level != Key)
	{
		GGhosts.Level = Key;
		GGhosts.Attempts.Clear();
	}
	if (GGhosts.Attempts.Size() >= MaxGhosts)
	{
		GGhosts.Attempts.Erase(GGhosts.Attempts.begin());
	}
	GGhosts.Attempts.PushBack(Ghost);
	Ghost = model::GhostTrack();
}

void GhostTrails::Update(const ReplaySession* const InReplay, const float InNow, const Vehicle* const InPlayer)
{
	if (!InReplay)
	{
		return;
	}
	if (!InReplay->IsPlayback())
	{
		if (InPlayer && !InPlayer->IsDestroying())
		{
			Ghost.Add(InNow, InPlayer->GetPosition());
		}
		return;
	}
	if (!GhostLayer || GGhosts.Level != InReplay->GetPreconditions().Level)
	{
		return;
	}
	// Every earlier attempt at once; the newer, the bluer.
	GhostLayer->clear();
	for (std::size_t Index = 0; Index < GGhosts.Attempts.Size(); ++Index)
	{
		if (const model::GhostSample* const Sample = GGhosts.Attempts[Index].Find(InNow))
		{
			const float Share{ static_cast<float>(Index + 1) / static_cast<float>(GGhosts.Attempts.Size()) };
			GhostLayer->drawSolidCircle(cocos2d::Vec2(Sample->Position.X, Sample->Position.Y), TileSize * 0.3f, 0.0f, 20, cocos2d::Color4F(1.0f - Share, 0.5f, Share, 0.35f));
		}
	}
}
} // namespace game::view::cocos
