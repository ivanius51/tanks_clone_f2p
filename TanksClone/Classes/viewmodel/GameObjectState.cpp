#include "viewmodel/GameObjectState.h"

#include <string>

#include "model/base/Log.h"

#include "core/GameContext.h"
#include "model/base/Scheduler.h"
#include "model/combat/GameEvents.h"
#include "model/base/SimulationClock.h"
#include "game/control/GameCommand.h"

namespace game::viewmodel
{

model::GameObject& GameObjectState::GetModel()
{
	return Model;
}

const model::GameObject& GameObjectState::GetModel() const
{
	return Model;
}

void GameObjectState::Configure(const model::JsonValue::Object& InData)
{
	Model.Configure(InData);
#ifdef TANKS_LIFE_LOG
	const auto Text = [&InData](const char* const InKey)
	{
		const model::JsonValue* const Value = InData.Find(InKey);
		return Value && Value->IsString() ? Value->AsString() : std::string();
	};
	const std::string Name{ Text("name") };
	LifeLabel = Text("object_type") + " " + (Name.empty() ? Text("texture_path") : Name);
	LIFE_LOG("life + object %s %p", LifeLabel.c_str(), static_cast<const void*>(this));
#endif
}

void GameObjectState::Reinit()
{
	if (Visual)
	{
		SetVisual(nullptr);
	}
	OwnedVisual.Reset();
	Model = model::GameObject();
	Attachments = model::AttachmentSet();
	OnDestroyCallback = nullptr;
	StopListeningForKill();
	OnKilledCallback = nullptr;
	bDestroyOnDetach = false;
	bUpdating = false;
	bInWorld = false;
	LastUpdateTime = 0.0f;
	Build();
}

int GameObjectState::GetHealth() const
{
	return Model.GetHealth();
}

int GameObjectState::GetMaxHealth() const
{
	return Model.GetMaxHealth();
}

int GameObjectState::GetDamage() const
{
	return Model.GetDamage();
}

bool GameObjectState::IsMovable() const
{
	return Model.IsMovable();
}

bool GameObjectState::IsDestroyable() const
{
	return Model.IsDestroyable();
}

FPersistentString GameObjectState::GetHitEffect() const
{
	return Model.GetHitEffect();
}

bool GameObjectState::IsPassable() const
{
	return Model.IsPassable();
}

bool GameObjectState::IsFlyable() const
{
	return Model.IsFlyable();
}

bool GameObjectState::IsPlayer() const
{
	return Model.IsPlayer();
}

void GameObjectState::SetPlayer(const bool bInIsPlayer)
{
	Model.SetPlayer(bInIsPlayer);
}

FTransientString GameObjectState::GetName() const
{
	return Model.GetName();
}

void GameObjectState::SetName(const std::string_view InName)
{
	Model.SetName(InName);
}

EObjectType GameObjectState::GetType() const
{
	return Model.GetType();
}

ETeam GameObjectState::GetTeam() const
{
	return Model.GetTeam();
}

void GameObjectState::SetTeam(const ETeam InTeam)
{
	Model.SetTeam(InTeam);
}

ports::IObjectVisual* GameObjectState::GetVisual() const
{
	return Visual;
}

void GameObjectState::ApplyDamage(const int InDamage, const DamageSource InSource)
{
	const model::GameObject::EDamageResult Result{ Model.ApplyDamage(InDamage, InSource) };
	if (Result == model::GameObject::EDamageResult::Ignored)
	{
		return;
	}

	OnDamaged(InDamage);
	if (Model.GetHealth() == 0)
	{
		Kill();
	}
}

DamageSource GameObjectState::GetLastDamageSource() const
{
	return Model.GetLastDamageSource();
}

int GameObjectState::GetLastOverkill() const
{
	return Model.GetLastOverkill();
}

FPersistentString GameObjectState::GetTexturePath() const
{
	return Model.GetTexturePath();
}

void GameObjectState::Kill()
{
	OnKilled();
	NotifyKilled();
	Destroy();
}

void GameObjectState::Heal(const int InAmount)
{
	Model.Heal(InAmount);
}

void GameObjectState::SetHealth(const int InHealth)
{
	Model.SetHealth(InHealth);
}

void GameObjectState::Destroy()
{
	if (!Model.BeginDestroy())
	{
		return;
	}
	OnDestroying();

	if (!Visual)
	{
		OnDestroy();
		return;
	}

	Visual->SetVisible(false);
	Visual->RemoveFromParentLater();
	// A node that is not running never fires its exit callback, so finish the detach here.
	if (!Visual->IsRunning())
	{
		OnVisualDetached();
	}
}

bool GameObjectState::IsDestroying() const
{
	return Model.IsDestroying();
}

void GameObjectState::OnCommandReceived(const GameCommand& /*InCommand*/)
{
}

void GameObjectState::RescaleMaxHealth(const int InMaxHealth)
{
	Model.RescaleMaxHealth(InMaxHealth);
}

void GameObjectState::SetMaxHealth(const int InHealth)
{
	Model.SetMaxHealth(InHealth);
}

void GameObjectState::SetDamage(const int InDamage)
{
	Model.SetDamage(InDamage);
}

void GameObjectState::SetMovable(const bool bInIsMovable)
{
	Model.SetMovable(bInIsMovable);
}

void GameObjectState::SetDestroyable(const bool bInIsDestroyable)
{
	Model.SetDestroyable(bInIsDestroyable);
}

void GameObjectState::SetPassable(const bool bInIsPassable)
{
	Model.SetPassable(bInIsPassable);
}

void GameObjectState::SetFlyable(const bool bInIsFlyable)
{
	Model.SetFlyable(bInIsFlyable);
}

void GameObjectState::SetType(const EObjectType InType)
{
	Model.SetType(InType);
}

void GameObjectState::SetVisual(ports::IObjectVisual* const InVisual)
{
	if (Visual != InVisual)
	{
		if (Visual)
		{
			Visual->SetOnDetached(nullptr);
			Visual->UnscheduleUpdate();
			Visual->Release();
		}
		Visual = InVisual;
		bInWorld = InVisual != nullptr;
	}
	if (Visual)
	{
		Visual->SetPosition(Model.GetPosition());
		Visual->SetRotation(Model.GetRotation());
		// The visual built from the config knows the size and scale it was given; from here on the model owns them.
		Model.SetSize(Visual->GetSize());
		Model.SetScale(Visual->GetScale());
		Visual->SetOnDetached([this]()
			{ OnVisualDetached(); });
		Attachments.SetListener([this](const model::Attachment& InAttachment, const model::AttachmentSet::EChange InChange)
			{
				if (Visual)
				{
					Visual->ApplyAttachment(InAttachment, InChange);
				} });
		for (const model::Attachment& Item : Attachments.GetAll())
		{
			Visual->ApplyAttachment(Item, model::AttachmentSet::EChange::Added);
		}
	}
}

void GameObjectState::AdoptVisual(TUniquePtr<ports::IObjectVisual> InVisual)
{
	ports::IObjectVisual* const Raw = InVisual.Get();
	SetVisual(Raw);
	OwnedVisual = std::move(InVisual);
}

model::Vec2f GameObjectState::GetPosition() const
{
	return Model.GetPosition();
}

void GameObjectState::SetPosition(const model::Vec2f& InPosition)
{
	Model.SetPosition(InPosition);
	if (Visual)
	{
		Visual->SetPosition(InPosition);
	}
}

float GameObjectState::GetRotation() const
{
	return Model.GetRotation();
}

void GameObjectState::SetRotation(const float InRotation)
{
	Model.SetRotation(InRotation);
	if (Visual)
	{
		Visual->SetRotation(InRotation);
	}
}

void GameObjectState::SetVisualOpacity(const float InOpacity) const
{
	if (Visual)
	{
		Visual->SetOpacity(InOpacity);
	}
}

void GameObjectState::RefreshVisualMetrics()
{
	if (Visual)
	{
		Model.SetSize(Visual->GetSize());
		Model.SetScale(Visual->GetScale());
	}
}

model::Vec2f GameObjectState::GetVisualScreenPoint(const model::Vec2f& InPoint) const
{
	return Visual ? Visual->GetScreenPoint(InPoint) : InPoint;
}

void GameObjectState::SetVisualScale(const float InScale)
{
	Model.SetScale(model::Vec2f(InScale, InScale));
	if (Visual)
	{
		Visual->SetScale(InScale);
	}
}

void GameObjectState::FitVisualToConfiguredSize(const float InTileSize)
{
	if (!Visual || Model.GetSizeTiles() <= 0.0f)
	{
		return;
	}
	const model::Vec2f Fit{ Model.ComputeFitScale(Visual->GetSize(), InTileSize) };
	Visual->SetScaleXY(Fit);
	Model.SetScale(Fit);
}

void GameObjectState::SetVisualAnimationSpeed(const std::string_view InLayer, const float InSpeed) const
{
	if (Visual)
	{
		Visual->SetAnimationSpeed(InLayer, InSpeed);
	}
}

void GameObjectState::SetVisualVisible(const bool bInVisible) const
{
	if (Visual)
	{
		Visual->SetVisible(bInVisible);
	}
}

void GameObjectState::ScheduleVisualRepeating(const std::string_view InKey, const float InInterval, const TFunction<void()>& InAction) const
{
	if (Visual)
	{
		Visual->ScheduleRepeating(InKey, InInterval, InAction);
	}
}

void GameObjectState::SetCulled(const bool bInCulled) const
{
	if (Visual)
	{
		Visual->SetCulled(bInCulled);
	}
}

bool GameObjectState::HasVisualParent() const
{
	return Visual && Visual->HasParent();
}

void GameObjectState::PlayEffect(const std::string_view InEffectId, const model::Vec2f& InPosition, const model::Vec2f& InShotDirection, const model::EffectStyle& InStyle) const
{
	if (Visual)
	{
		Visual->Present(ports::PresentationEvent::MakeEffect(InEffectId, InPosition, InShotDirection, InStyle));
	}
}

void GameObjectState::PlayExplosion(const model::Vec2f& InPosition, const bool bInBig) const
{
	if (Visual)
	{
		Visual->Present(ports::PresentationEvent::MakeExplosion(InPosition, bInBig));
	}
}

void GameObjectState::PlayRecoil(const model::Vec2f& InShotDirection) const
{
	if (Visual)
	{
		Visual->Present(ports::PresentationEvent::MakeRecoil(InShotDirection));
	}
}

void GameObjectState::PlayRepairPulse(const model::Vec2f& InPosition) const
{
	if (Visual)
	{
		Visual->Present(ports::PresentationEvent::MakeRepairPulse(InPosition));
	}
}

void GameObjectState::PlayTankHit(const model::Vec2f& InShotDirection) const
{
	if (Visual)
	{
		Visual->Present(ports::PresentationEvent::MakeTankHit(InShotDirection));
	}
}

void GameObjectState::PlayTankShot(const model::Vec2f& InMuzzle, const model::Vec2f& InDirection, const model::EffectStyle& InFlash) const
{
	if (Visual)
	{
		Visual->Present(ports::PresentationEvent::MakeTankShot(InMuzzle, InDirection, InFlash));
	}
}

void GameObjectState::PlayTankDestroyed(ports::IObjectVisual* const InWreck) const
{
	if (Visual)
	{
		Visual->Present(ports::PresentationEvent::MakeTankDestroyed(InWreck));
	}
}

model::Vec2f GameObjectState::GetVisualSize() const
{
	return Model.GetSize();
}

model::Vec2f GameObjectState::GetVisualScale() const
{
	return Model.GetScale();
}

void GameObjectState::OnVisualDetached()
{
	if (!Visual)
	{
		return;
	}

	// Gameplay objects live on the heap and are dropped by the factory's lists while this runs; a bare state may sit on the stack.
	THandle<GameObjectState> SelfGuard;
	if (bDestroyOnDetach)
	{
		SelfGuard = THandle<GameObjectState>(this);
	}

	ports::IObjectVisual* const DetachedVisual = Visual;
	Visual = nullptr;
	bInWorld = false;
	DetachedVisual->UnscheduleUpdate();
	DetachedVisual->Release();
	if (IsDestroying())
	{
		OnDestroy();
	}
	else if (bDestroyOnDetach)
	{
		Destroy();
	}
}

GameObjectState::~GameObjectState()
{
	StopListeningForKill();
	StopUpdating();
	if (Visual)
	{
		SetVisual(nullptr);
	}
}

void GameObjectState::Update(float /*InDelta*/)
{
	if (IsDestroying() || (Visual && !Visual->IsRunning()))
	{
		return;
	}
	LastUpdateTime = static_cast<float>(GameContext::Get<model::SimulationClock>().GetNow());
}

void GameObjectState::OnDamaged(int /*InDamage*/)
{
}

void GameObjectState::OnKilled()
{
}

void GameObjectState::SetOnDestroyCallback(const TFunction<void(GameObjectState*)>& InOnDestroyCallback)
{
	OnDestroyCallback = InOnDestroyCallback;
}

void GameObjectState::SetOnKilledCallback(const TFunction<void(GameObjectState&)>& InOnKilledCallback)
{
	// The reaction rides on the level's events; it is dropped when the object is reused or gone.
	StopListeningForKill();
	OnKilledCallback = InOnKilledCallback;
	if (OnKilledCallback)
	{
		KilledListener = GameContext::Get<model::GameEvents>().Listen("object.killed", [this](const model::GameEvent&)
			{ OnKilledCallback(*this); }, GetEventSubject());
	}
}

void GameObjectState::StopListeningForKill()
{
	if (KilledListener != 0 && GameContext::Get().IsInitialized())
	{
		GameContext::Get<model::GameEvents>().Unlisten(KilledListener);
	}
	KilledListener = 0;
}

void GameObjectState::NotifyKilled()
{
	// Anyone may react to it through the level's events, the subject being this object (see GetEventSubject).
	GameContext::Get<model::GameEvents>().Emit("object.killed", GameContext::Get<model::SimulationClock>().GetNow(), GetEventSubject());
}

void GameObjectState::OnDestroying()
{
}

void GameObjectState::OnDestroy()
{
	LIFE_LOG("life - object %s %p", LifeLabel.c_str(), static_cast<const void*>(this));
	if (Visual)
	{
		Visual->UnscheduleUpdate();
	}

	auto CurrentCallback{ std::move(OnDestroyCallback) };
	OnDestroyCallback = nullptr;
	if (CurrentCallback)
	{
		CurrentCallback(this);
	}
}

} // namespace game::viewmodel
