#include "scenes/battle/BattleDirector.h"

#include <cmath>
#include <optional>
#include <string_view>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/EventReport.h"
#include "game/ObjectsFactory.h"
#include "game/ai/TankAi.h"
#include "game/objects/Pickup.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "model/base/ConfigNode.h"
#include "model/base/Random.h"
#include "scenes/battle/BattleCommon.h"
#include "services/ConfigRefs.h"
#include "services/MusicManager.h"
#include "ui/CocosConvert.h"
#include "ui/RenderOrder.h"

namespace game::view::cocos
{
namespace
{
	constexpr int KillScore = 100;
	constexpr int KillCoins = 10;
}

void BattleDirector::LoadDrops()
{
	if (const model::IConfigNode* const DropsNode = GameContext::Get<ConfigReader>().GetConfig(ConfigPath(ids::configs::Drops)).FindChild("drops"))
	{
		Drops.Load(*DropsNode);
	}
}

void BattleDirector::OnEnemyKilled(GameObjectState& InEnemy, const bool bInCountsForWin)
{
	if (*Context.bFinished)
	{
		return;
	}

	const bool bPlayerKill = InEnemy.GetLastDamageSource() != ETeam::Enemy;
	if (bInCountsForWin && bPlayerKill)
	{
		++Context.Session->Defeated;
		if (Context.Session->TotalEnemies > 0 && Context.Session->Defeated >= GameContext::Get<MusicManager>().GetIntenseProgress() * Context.Session->TotalEnemies)
		{
			GameContext::Get<MusicManager>().Request(model::MusicMood::Intense);
		}
	}
	else if (bInCountsForWin && *Context.Spawner)
	{
		(*Context.Spawner)->SendReplacement();
	}
	auto CurrentTank = ObjectCast<Vehicle>(&InEnemy);
	events::Report("enemy.destroyed");
	if (bPlayerKill)
	{
		events::Report("enemy.killed");
		++Context.Session->Kills;
		Context.Session->Score += CurrentTank ? CurrentTank->GetScoreReward() : KillScore;
		if (!Context.bCustom)
		{
			Context.Session->Coins += ScaleCoins(CurrentTank ? CurrentTank->GetCoinReward() : KillCoins);
		}
	}

	if (CurrentTank)
	{
		DropPickup(*CurrentTank);
		SpawnSplitParts(*CurrentTank);
	}
}

void BattleDirector::SetUpEnemy(Vehicle& InEnemy, const bool bInCountsForWin)
{
	if (!Context.bTestRun)
	{
		InEnemy.ApplyDifficulty(CurrentDifficulty());
	}
	if (InEnemy.GetAi())
	{
		InEnemy.GetAi()->ApplyFeatures(Context.Level->AiFeatures);
	}
	InEnemy.SetOnKilledCallback([this, bInCountsForWin](GameObjectState& InObject)
		{ OnEnemyKilled(InObject, bInCountsForWin); });
	InEnemy.SetOnPhaseCallback([this](Vehicle& InBoss, const TankPhaseDef& InPhase)
		{
				if (!*Context.bFinished)
				{
					SpawnBeside(InBoss, InPhase.SummonConfig.View(), InPhase.SummonCount, InPhase.SummonSpacingTiles);
				} });
	if (InEnemy.HasPhases())
	{
		GameContext::Get<MusicManager>().Request(model::MusicMood::Intense);
	}
	events::Report("enemy.spawned");
	if (*Context.Script)
	{
		(*Context.Script)->OnEnemySpawned(InEnemy);
	}
}

void BattleDirector::SpawnSplitParts(const Vehicle& InEnemy)
{
	if (InEnemy.GetSplitCount() <= 0 || InEnemy.GetSplitInto().IsEmpty() || !InEnemy.GetVisual())
	{
		return;
	}
	DroneBay Bay;
	Bay.Config = std::string(InEnemy.GetSplitInto().View());
	Bay.Position = view::cocos::ToCocos(InEnemy.GetPosition());
	Bay.Back = cocos2d::Vec2(-InEnemy.GetDirection().X, -InEnemy.GetDirection().Y);
	Bay.Remaining = InEnemy.GetSplitCount();
	DroneBays.PushBack(Bay);
}

void BattleDirector::Update(const float InDelta)
{
	constexpr float LaunchOffsetTiles = 0.5f;
	constexpr float MaxWaitSeconds = 3.0f;
	for (size_t Index = DroneBays.Size(); Index-- > 0;)
	{
		DroneBay& Bay = DroneBays[Index];
		Bay.Waited += InDelta;
		// The next part waits until the last one has left the doorway.
		if (Bay.Last && !Bay.Last->IsDestroying() && view::cocos::ToCocos(Bay.Last->GetPosition()).distance(Bay.Position) < TileSize * (LaunchOffsetTiles + 1.0f) && Bay.Waited < MaxWaitSeconds)
		{
			continue;
		}
		// Back first; a wall there turns the exit to a side, then to the front.
		const cocos2d::Vec2 Exits[] = { Bay.Back, cocos2d::Vec2(Bay.Back.y, -Bay.Back.x), cocos2d::Vec2(-Bay.Back.y, Bay.Back.x), -Bay.Back };
		bool bLaunched = false;
		for (const cocos2d::Vec2& Exit : Exits)
		{
			auto Part = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(Bay.Config, Context.World, PositionOverride(Bay.Position + Exit * (TileSize * LaunchOffsetTiles)));
			if (!Part)
			{
				continue;
			}
			Part->SetBounds(view::cocos::FromCocos(*Context.Playfield));
			if (!Part->IsAreaFree(Part->GetCollisionRect()))
			{
				Part->Destroy();
				continue;
			}
			Part->TurnTo(model::TurnState::Normalize(std::atan2(Exit.x, Exit.y) * 180.0f / 3.14159265f));
			SetUpEnemy(*Part, false);
			Bay.Last = Part;
			Bay.Waited = 0.0f;
			--Bay.Remaining;
			bLaunched = true;
			break;
		}
		if (Bay.Remaining <= 0 || (!bLaunched && Bay.Waited > MaxWaitSeconds * 2.0f))
		{
			DroneBays.RemoveAt(Index);
		}
	}
}

void BattleDirector::SpawnBeside(const Vehicle& InEnemy, const std::string_view InConfig, const int InCount, const float InSpacingTiles)
{
	if (InCount <= 0 || InConfig.empty() || !InEnemy.GetVisual())
	{
		return;
	}
	const cocos2d::Vec2 Center = view::cocos::ToCocos(InEnemy.GetPosition());
	const cocos2d::Vec2 Side(InEnemy.GetDirection().Y, -InEnemy.GetDirection().X);
	const float Spacing = TileSize * InSpacingTiles;
	for (int Index = 0; Index < InCount; ++Index)
	{
		const float Offset = (Index - (InCount - 1) * 0.5f) * Spacing;
		auto Part = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(InConfig, Context.World, PositionOverride(Center + Side * Offset));
		if (!Part)
		{
			continue;
		}
		Part->SetBounds(view::cocos::FromCocos(*Context.Playfield));
		// Born beside a wall or a wreck, a part would be stuck in it: it comes out of the wreck backwards, like a drone leaving its carrier.
		const model::Vec2f Born = Part->GetPosition();
		const model::Vec2f Back(-InEnemy.GetDirection().X, -InEnemy.GetDirection().Y);
		constexpr float BackStep = 0.5f;
		constexpr int BackSteps = 6;
		for (int Step = 0; Step <= BackSteps && !Part->IsAreaFree(Part->GetCollisionRectAt(Born + Back * (TileSize * BackStep * Step))); ++Step)
		{
			if (Step < BackSteps)
			{
				Part->SetPosition(Born + Back * (TileSize * BackStep * (Step + 1)));
			}
		}
		Part->TurnTo(model::TurnState::Normalize(InEnemy.GetRotation()));
		SetUpEnemy(*Part, false);
	}
}

void BattleDirector::DropPickup(const Vehicle& InEnemy)
{
	const float ChanceScale = Context.bTestRun ? 1.0f : CurrentDifficulty().Drops;
	const std::optional<std::string> Pickup = Drops.Roll(std::string(InEnemy.GetDropTable().View()), model::GameRandom(), ChanceScale);
	if (!Pickup || !InEnemy.GetVisual())
	{
		return;
	}
	++Context.Session->Drops;
	SpawnPickup(config_refs::ResolveName(*Pickup).View(), view::cocos::ToCocos(InEnemy.GetPosition()));
}

void BattleDirector::SpawnCrate(const cocos2d::Vec2& InPosition, const std::string_view InContents)
{
	SpawnContainer(ConfigPath(ids::configs::Crate), InPosition, InContents);
}

void BattleDirector::SpawnBuilding(const std::string_view InConfigPath, const cocos2d::Vec2& InCenter)
{
	SpawnContainer(InConfigPath, InCenter, "");
}

void BattleDirector::SpawnContainer(const std::string_view InConfigPath, const cocos2d::Vec2& InPosition, const std::string_view InContents)
{
	model::JsonValue::Object Overrides = PositionOverride(InPosition);
	if (!InContents.empty())
	{
		Overrides.InsertOrAssign("contents", model::JsonValue(std::string(InContents)));
	}
	auto Crate = GameContext::Get<ObjectsFactory>().CreateFromConfig<GameObjectState>(InConfigPath, Context.World, Overrides);
	if (!Crate)
	{
		return;
	}
	Crate->SetOnKilledCallback([this, InPosition](GameObjectState& InCrate)
		{
				const Wall* const Box = ObjectCast<Wall>(&InCrate);
				if (!Box)
				{
					return;
				}
				std::optional<std::string> Pickup;
				if (!Box->GetContents().empty())
				{
					Pickup = Box->GetContents();
				}
				else
				{
					Pickup = Drops.Roll(Box->GetDropTable(), model::GameRandom());
					if (Pickup)
					{
						Pickup = std::string(config_refs::ResolveName(*Pickup).View());
					}
				}
				if (Pickup)
				{
					SpawnPickup(*Pickup, InPosition);
				} });
}

void BattleDirector::SpawnPickup(const std::string_view InConfig, const cocos2d::Vec2& InPosition)
{
	model::JsonValue::Object Overrides = PositionOverride(InPosition);
	Overrides.InsertOrAssign("zorder", model::JsonValue(view::cocos::GetZOrder(model::RenderLayer::Pickups)));
	auto Dropped = GameContext::Get<ObjectsFactory>().CreateFromConfig<Pickup>(InConfig, Context.World, Overrides);
	if (Dropped)
	{
		Dropped->SetOnPicked([this]()
			{
					++Context.Session->DropsPicked;
					events::Report("pickup.taken"); });
		Dropped->SetOnCoins([this](const int InAmount)
			{
					if (!Context.bCustom)
					{
						Context.Session->Coins += ScaleCoins(InAmount);
					} });
	}
}
} // namespace game::view::cocos
