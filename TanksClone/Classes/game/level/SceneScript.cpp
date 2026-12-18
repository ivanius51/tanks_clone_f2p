#include "game/level/SceneScript.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/control/GameCommand.h"
#include "game/ObjectsFactory.h"
#include "game/ai/TankAi.h"
#include "game/components/Buff.h"
#include "game/objects/Vehicle.h"
#include "model/ai/AiTactic.h"
#include "model/combat/GameEvents.h"
#include "model/base/MathTypes.h"

namespace game
{

namespace
{
	constexpr float ArriveShare{ 0.1f }; // of a tile
	constexpr float FacingDot{ 0.9f };
	constexpr float ReleaseCameraSeconds{ 1.0f };
	const std::string EnemySlotPrefix{ "enemy#" };
	const std::string DestroyedEvent{ ".destroyed" };
	const std::string PlayerActor{ "player" };

}

SceneScript::SceneScript(const model::Script& InScript, const int InMapRows, TFunction<void(const std::string&)> InShowCaption)
	: MapRows(InMapRows)
	, Player(InScript)
	, ShowCaptionText(std::move(InShowCaption))
{
	for (const auto& [Actor, Slot] : InScript.Actors)
	{
		SlotToActor[Slot] = Actor.View();
	}
}

void SceneScript::OnEnemySpawned(Vehicle& InEnemy)
{
	++EnemiesSpawned;
	// A destroyed actor's memory can be reused by the new tank: drop any actor bound to that address.
	for (auto It = Actors.begin(); It != Actors.end();)
	{
		It = It->Value == &InEnemy ? Actors.Erase(It) : std::next(It);
	}
	const std::string* const Found = SlotToActor.Find(EnemySlotPrefix + std::to_string(EnemiesSpawned));
	if (!Found || !IsRunning())
	{
		return;
	}
	const FPersistentString ActorId{ *Found };
	Actors[ActorId] = &InEnemy;
	Bound[ActorId] = true;
	InEnemy.SetAiSuspended(true);
	InEnemy.SetFriendlyFire(true);
}

void SceneScript::Update(const float InDelta)
{
	if (!FocusActor.empty())
	{
		const Vehicle* const Followed = FocusActor == PlayerActor ? (PlayerSource ? PlayerSource() : nullptr) : FindActor(FocusActor);
		if (Followed && Followed->IsInWorld())
		{
			const model::Vec2f Position{ Followed->GetPosition() };
			Camera.SetFocusPoint(model::Vec2f(Position.X, Position.Y));
		}
	}
	if (Player.IsRunning())
	{
		Player.Update(InDelta, *this);
	}
	if (!Player.IsRunning() && !bReleased)
	{
		ReleaseActors();
	}
}

void SceneScript::SetInputLocked(const bool bInLocked)
{
	if (InputLockHandler)
	{
		InputLockHandler(bInLocked);
	}
}

void SceneScript::CameraZoom(const float InZoom, const float InSeconds)
{
	Camera.SetZoom(InZoom, InSeconds);
}

void SceneScript::CameraFocus(const std::string& InActor, const float InSeconds)
{
	FocusActor = InActor;
	const Vehicle* const Followed = InActor == PlayerActor ? (PlayerSource ? PlayerSource() : nullptr) : FindActor(InActor);
	if (!Followed || !Followed->IsInWorld())
	{
		return;
	}
	const model::Vec2f Position{ Followed->GetPosition() };
	Camera.FocusOn(model::Vec2f(Position.X, Position.Y), InSeconds);
}

void SceneScript::CameraMove(const model::Vec2f& InCell, const float InSeconds)
{
	FocusActor.clear();
	Camera.FocusOn(model::Vec2f((InCell.X + 0.5f) * TileSize, CellToWorldY(InCell.Y + 0.5f)), InSeconds);
}

void SceneScript::CameraReset(const float InSeconds)
{
	FocusActor.clear();
	Camera.Reset(InSeconds);
}

bool SceneScript::IsRunning() const
{
	return Player.IsRunning();
}

Vehicle* SceneScript::FindActor(const std::string_view InActor) const
{
	Vehicle* const* const Found = Actors.Find(InActor);
	if (!Found)
	{
		return nullptr;
	}
	// The pointer is used only while the factory still holds that tank alive.
	Vehicle* Alive{ nullptr };
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InTank)
		{
		if (&InTank == *Found && !InTank.IsDestroying() && InTank.IsInWorld())
		{
			Alive = &InTank;
		} });
	return Alive;
}

bool SceneScript::HasActor(const std::string& InActor) const
{
	if (InActor == PlayerActor)
	{
		return PlayerSource && PlayerSource() != nullptr;
	}
	return FindActor(InActor) != nullptr;
}

bool SceneScript::IsAt(const std::string& InActor, const model::Vec2f& InCell) const
{
	const Vehicle* const Actor = FindActor(InActor);
	return Actor && Actor->GetPosition().DistanceTo(model::Vec2f((InCell.X + 0.5f) * TileSize, CellToWorldY(InCell.Y + 0.5f))) <= TileSize * ArriveShare;
}

bool SceneScript::IsFacing(const std::string& InActor, const std::string& InTarget) const
{
	const Vehicle* const Actor = FindActor(InActor);
	const Vehicle* const Target = FindActor(InTarget);
	if (!Actor || !Target)
	{
		return false;
	}
	const auto Towards{ (Target->GetPosition() - Actor->GetPosition()).Normalized() };
	return Actor->GetDirection().Dot(Towards) >= FacingDot && !Actor->IsTurning();
}

bool SceneScript::IsGone(const std::string& InActor) const
{
	return Bound.Find(InActor) != nullptr && !HasActor(InActor);
}

float SceneScript::CellToWorldY(const float InRow) const
{
	return (static_cast<float>(MapRows) - InRow) * TileSize;
}

float SceneScript::WorldYToRow(const float InWorldY) const
{
	return static_cast<float>(MapRows) - InWorldY / TileSize;
}

model::Vec2f SceneScript::GetCell(const std::string& InActor) const
{
	const Vehicle* const Actor = FindActor(InActor);
	if (!Actor)
	{
		return model::Vec2f();
	}
	const model::Vec2f Position{ Actor->GetPosition() };
	return model::Vec2f(std::floor(Position.X / TileSize), std::floor(WorldYToRow(Position.Y)));
}

bool SceneScript::HasEvent(const std::string& InEvent) const
{
	if (InEvent.size() > DestroyedEvent.size() && InEvent.compare(InEvent.size() - DestroyedEvent.size(), DestroyedEvent.size(), DestroyedEvent) == 0)
	{
		const std::string Actor{ InEvent.substr(0, InEvent.size() - DestroyedEvent.size()) };
		return IsGone(Actor);
	}
	return GameContext::Get<model::GameEvents>().Has(InEvent);
}

void SceneScript::SteerTowards(Vehicle& InActor, const model::Vec2f& InPoint, const bool bInMove)
{
	const model::Vec2f Offset{ InPoint - InActor.GetPosition() };
	// A move goes down or up first, then sideways: level rows near the spawns are kept open for it.
	const bool bAlongX{ bInMove ? std::abs(Offset.Y) <= TileSize * ArriveShare : std::abs(Offset.X) >= std::abs(Offset.Y) };
	ECommandType Command{ ECommandType::Undefined };
	if (bAlongX)
	{
		Command = Offset.X > 0.0f ? ECommandType::MoveRight : ECommandType::MoveLeft;
	}
	else
	{
		Command = Offset.Y > 0.0f ? ECommandType::MoveForward : ECommandType::MoveBack;
	}
	const auto Wanted{ bAlongX ? model::Vec2f(Offset.X > 0.0f ? 1.0f : -1.0f, 0.0f) : model::Vec2f(0.0f, Offset.Y > 0.0f ? 1.0f : -1.0f) };
	if (!bInMove && InActor.GetDirection().Dot(Wanted) >= FacingDot)
	{
		return;
	}
	if (!InActor.IsRunning() || InActor.GetDirection().Dot(Wanted) < FacingDot)
	{
		InActor.OnCommandReceived(GameCommand(Command));
	}
}

void SceneScript::MoveTo(const std::string& InActor, const model::Vec2f& InCell)
{
	if (Vehicle* const Actor = FindActor(InActor))
	{
		SteerTowards(*Actor, model::Vec2f((InCell.X + 0.5f) * TileSize, CellToWorldY(InCell.Y + 0.5f)), true);
	}
}

void SceneScript::Face(const std::string& InActor, const std::string& InTarget)
{
	Vehicle* const Actor = FindActor(InActor);
	const Vehicle* const Target = FindActor(InTarget);
	if (Actor && Target)
	{
		SteerTowards(*Actor, Target->GetPosition(), false);
	}
}

void SceneScript::Shoot(const std::string& InActor)
{
	if (Vehicle* const Actor = FindActor(InActor))
	{
		Actor->OnCommandReceived(GameCommand(ECommandType::Shoot));
	}
}

void SceneScript::ShowCaption(const std::string& InText)
{
	if (ShowCaptionText)
	{
		ShowCaptionText(InText);
	}
}

void SceneScript::StopActor(const std::string& InActor)
{
	if (Vehicle* const Actor = FindActor(InActor))
	{
		Actor->OnCommandReceived(GameCommand(ECommandType::Stop));
	}
}

void SceneScript::SetHealth(const std::string& InActor, const float InShare)
{
	if (Vehicle* const Actor = FindActor(InActor))
	{
		Actor->SetHealth(std::max(1, static_cast<int>(std::round(Actor->GetMaxHealth() * InShare))));
	}
}

void SceneScript::ApplyBuff(const std::string& InActor, const std::string& InBuff)
{
	Vehicle* const Actor = FindActor(InActor);
	const model::BuffDef* const Found = GameContext::Get<BuffCatalog>().Find(InBuff);
	if (Actor && Found)
	{
		model::BuffDef Permanent{ *Found };
		Permanent.Duration = -1.0f;
		Actor->GetBuffs().Add(Permanent);
	}
}

void SceneScript::SetTactic(const std::string& InActor, const std::string& InTactic)
{
	Vehicle* const Actor = FindActor(InActor);
	if (!Actor || !Actor->GetAi())
	{
		return;
	}
	for (std::size_t Index = 0; Index < static_cast<std::size_t>(model::EAiTactic::Count); ++Index)
	{
		if (model::GetTacticName(static_cast<model::EAiTactic>(Index)) == InTactic)
		{
			Actor->GetAi()->ForceTactic(static_cast<model::EAiTactic>(Index));
			Actor->GetAi()->SetLockedToBase(static_cast<model::EAiTactic>(Index) == model::EAiTactic::AttackBase);
			return;
		}
	}
}

void SceneScript::EndLevel(const bool bInWin)
{
	if (EndLevelHandler)
	{
		EndLevelHandler(bInWin);
	}
}

int SceneScript::GetCounter(const std::string& InName) const
{
	return CounterSource ? CounterSource(InName) : 0;
}

bool SceneScript::IsPlayerInArea(const model::Vec2f& InOrigin, const model::Vec2f& InSize) const
{
	const Vehicle* const PlayerTank = PlayerSource ? PlayerSource() : nullptr;
	if (!PlayerTank || !PlayerTank->IsInWorld())
	{
		return false;
	}
	const model::Vec2f Position{ PlayerTank->GetPosition() };
	const float Column{ Position.X / TileSize };
	const float Row{ WorldYToRow(Position.Y) };
	return Column >= InOrigin.X && Column < InOrigin.X + InSize.X && Row >= InOrigin.Y && Row < InOrigin.Y + InSize.Y;
}

void SceneScript::ReleaseActors()
{
	bReleased = true;
	SetInputLocked(false);
	CameraReset(ReleaseCameraSeconds);
	for (const auto& Entry : Actors)
	{
		if (Vehicle* const Actor = FindActor(Entry.Key.View()))
		{
			Actor->SetAiSuspended(false);
		}
	}
}

} // namespace game
