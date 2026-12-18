#pragma once

#include "model/combat/GameEvents.h"

#include <string>
#include <string_view>

#include "core/ObjectEnumsFwd.h"
#include "model/combat/GameObject.h"
#include "ports/IObjectVisual.h"
#include "templates/TFunction.h"
#include "templates/TRefCountedHandle.h"
#include "templates/TUniquePtr.h"
#include "model/base/Scheduler.h"

namespace game
{
class GameCommand;
}

namespace game::viewmodel
{
/** Renderer-neutral projection and lifecycle events for a game object's gameplay model. */
class GameObjectState : public TRefCounted
{
public:
	GameObjectState() = default;
	~GameObjectState() override;
	GameObjectState(const GameObjectState&) = delete;
	GameObjectState& operator=(const GameObjectState&) = delete;

	model::GameObject& GetModel();
	const model::GameObject& GetModel() const;

	/** The parts fastened to the object; changes reach the visual, if any. */
	model::AttachmentSet& GetAttachments() { return Attachments; }

	virtual void Update(float InDelta);
	/** Below 1 while this object slows everybody else down; it then runs on unslowed time itself. */
	virtual float GetWorldTimeScale() const { return 1.0f; }

	void Destroy();
	bool IsDestroying() const;
	bool IsUpdating() const noexcept { return bUpdating; }
	/**
	 * Stands in the level and takes part in it. A view being attached places the object and its removal takes it out;
	 * a simulation without views places objects itself.
	 */
	bool IsInWorld() const noexcept { return bInWorld; }
	void SetInWorld(const bool bInPlaced) noexcept { bInWorld = bInPlaced; }

	virtual void Configure(const model::JsonValue::Object& InData);
	/** Puts a destroyed object back into the state Build left it in (no visual, callbacks or model changes), so a factory can reuse it. */
	virtual void Reinit();

	/** Called once when the object is gone; the factory keeps its lists by it. */
	void SetOnDestroyCallback(const TFunction<void(GameObjectState*)>& InOnDestroyCallback);
	/** The id this object has in the level's events (GameEvent::Subject): never 0, new again when the object is reused. */
	std::uint64_t GetEventSubject() const { return reinterpret_cast<std::uintptr_t>(this); }
	void SetOnKilledCallback(const TFunction<void(GameObjectState&)>& InOnKilledCallback);
	/** A gameplay object dies with its visual; a bare state (a model alone) lives on. */
	void SetDestroyOnDetach(bool bInDestroy) { bDestroyOnDetach = bInDestroy; }

	virtual int GetHealth() const;
	int GetMaxHealth() const;
	virtual int GetDamage() const;

	virtual bool IsMovable() const;
	virtual bool IsDestroyable() const;
	FPersistentString GetHitEffect() const;
	virtual bool IsPassable() const;
	virtual bool IsFlyable() const;

	bool IsPlayer() const;
	void SetPlayer(bool bInIsPlayer);

	FTransientString GetName() const;
	void SetName(std::string_view InName);

	EObjectType GetType() const;
	ETeam GetTeam() const;
	DamageSource GetLastDamageSource() const;
	void SetDamageOrigin(const DamageSource& InOrigin) { Model.SetDamageOrigin(InOrigin); }
	int GetLastOverkill() const;
	FPersistentString GetTexturePath() const;
	void SetTeam(ETeam InTeam);
	ports::IObjectVisual* GetVisual() const;
	void SetVisual(ports::IObjectVisual* InVisual);
	/** Takes over a visual built by the view layer; it lives as long as the object. */
	void AdoptVisual(TUniquePtr<ports::IObjectVisual> InVisual);

	virtual model::Vec2f GetPosition() const;
	void SetPosition(const model::Vec2f& InPosition);
	virtual float GetRotation() const;
	model::Vec2f GetVisualSize() const;
	bool HasVisualParent() const;
	void SetVisualOpacity(float InOpacity) const;
	void SetVisualScale(float InScale);
	/** Fits the visual to the configured "size_tiles" square; the model computes the scale, the visual only applies it. */
	void FitVisualToConfiguredSize(float InTileSize);
	/** Takes the size and scale the visual shows now, after a view changed its frame or scale on its own (a wreck). */
	void RefreshVisualMetrics();
	model::Vec2f GetVisualScreenPoint(const model::Vec2f& InPoint) const;
	void SetVisualAnimationSpeed(std::string_view InLayer, float InSpeed) const;
	void SetVisualVisible(bool bInVisible) const;
	/** Hidden by the camera while it does not see the object; state and simulation go on. */
	void SetCulled(bool bInCulled) const;
	void ScheduleVisualRepeating(std::string_view InKey, float InInterval, const TFunction<void()>& InAction) const;
	void PlayEffect(std::string_view InEffectId, const model::Vec2f& InPosition, const model::Vec2f& InShotDirection = model::Vec2f(), const model::EffectStyle& InStyle = model::EffectStyle()) const;
	void PlayExplosion(const model::Vec2f& InPosition, bool bInBig) const;
	void PlayRepairPulse(const model::Vec2f& InPosition) const;
	void PlayRecoil(const model::Vec2f& InShotDirection) const;
	/** A tank's reactions, handed to the visual as events. */
	void PlayTankHit(const model::Vec2f& InShotDirection) const;
	void PlayTankShot(const model::Vec2f& InMuzzle, const model::Vec2f& InDirection, const model::EffectStyle& InFlash) const;
	void PlayTankDestroyed(ports::IObjectVisual* InWreck) const;
	model::Vec2f GetVisualScale() const;
	void SetRotation(float InRotation);

	virtual void ApplyDamage(int InDamage, DamageSource InSource);
	void Heal(int InAmount);
	void SetHealth(int InHealth);

	virtual void OnCommandReceived(const GameCommand& InCommand);

	void RescaleMaxHealth(int InMaxHealth);

protected:
	void StartUpdating() { bUpdating = true; }
	void StopUpdating() { bUpdating = false; }

	void SetMaxHealth(int InHealth);
	void SetDamage(int InDamage);

	void SetMovable(bool bInIsMovable);
	void SetDestroyable(bool bInIsDestroyable);
	void SetPassable(bool bInIsPassable);
	void SetFlyable(bool bInIsFlyable);
	void SetType(EObjectType InType);

	virtual void OnVisualDetached();

	virtual void OnDamaged(int InDamage);
	virtual void OnKilled();
	virtual void NotifyKilled();
	virtual void OnDestroying();
	void Kill();
	virtual void OnDestroy();
	virtual bool Build() = 0;

private:
	model::GameObject Model;
	model::AttachmentSet Attachments;
	ports::IObjectVisual* Visual{ nullptr };
	TUniquePtr<ports::IObjectVisual> OwnedVisual;

	TFunction<void(GameObjectState*)> OnDestroyCallback;
	TFunction<void(GameObjectState&)> OnKilledCallback;
	model::GameEvents::ListenerId KilledListener{ 0 };
	void StopListeningForKill();
	bool bDestroyOnDetach{ false };
	/** "Type name" for the creation and removal lines of the log. */
	std::string LifeLabel;
	bool bUpdating{ false };
	bool bInWorld{ false };
	float LastUpdateTime{ 0.0f };
};
} // namespace game::viewmodel
