#pragma once

#include <string_view>

#include "core/ObjectEnumsFwd.h"
#include "model/base/MathTypesFwd.h"
#include "model/base/JsonValue.h"
#include "model/combat/DamageSource.h"
#include "templates/TStoredString.h"

namespace game::model
{
/** Gameplay data and rules shared by every game object, without engine dependencies. */
class GameObject
{
public:
	enum class EDamageResult
	{
		Ignored,
		Damaged,
		Killed
	};

	GameObject();

	void Configure(const JsonValue::Object& InData);

	int GetHealth() const;
	int GetMaxHealth() const;
	int GetDamage() const;

	bool IsMovable() const;
	bool IsDestroyable() const;
	FPersistentString GetHitEffect() const;
	bool IsPassable() const;
	bool IsFlyable() const;

	bool IsPlayer() const;
	void SetPlayer(bool bInIsPlayer);

	FTransientString GetName() const;
	void SetName(std::string_view InName);

	EObjectType GetType() const;
	ETeam GetTeam() const;
	DamageSource GetLastDamageSource() const;
	int GetLastOverkill() const;
	FPersistentString GetTexturePath() const;
	void SetTeam(ETeam InTeam);

	const Vec2f& GetPosition() const;
	void SetPosition(const Vec2f& InPosition);
	/** Size of the object's content before scaling, in pixels; the visual reports it when it is attached. */
	const Vec2f& GetSize() const { return Size; }
	void SetSize(const Vec2f& InSize) { Size = InSize; }
	const Vec2f& GetScale() const { return Scale; }
	void SetScale(const Vec2f& InScale) { Scale = InScale; }
	/** Side of the square the object is fitted to, in tiles ("size_tiles"); 0 when the content keeps its own size. */
	float GetSizeTiles() const { return SizeTiles; }
	/** What the object covers on the map in pixels: the configured square, or the content size times the scale. */
	Vec2f GetDisplaySize(float InTileSize) const;
	/** The scale that fits content of InContent pixels into the configured square; the current scale when none is configured. */
	Vec2f ComputeFitScale(const Vec2f& InContent, float InTileSize) const;
	float GetRotation() const;
	void SetRotation(float InRotation);

	EDamageResult ApplyDamage(int InDamage, DamageSource InSource);
	/** For damage that reaches the object around ApplyDamage, as carved walls do. */
	void SetDamageOrigin(const DamageSource& InOrigin)
	{
		LastDamageSource.bAbandoned = InOrigin.bAbandoned;
		LastDamageSource.Seat = InOrigin.Seat;
	}
	void Heal(int InAmount);
	void SetHealth(int InHealth);

	bool BeginDestroy();
	bool IsDestroying() const;

	void RescaleMaxHealth(int InMaxHealth);
	void SetMaxHealth(int InHealth);
	void SetDamage(int InDamage);

	void SetMovable(bool bInIsMovable);
	void SetDestroyable(bool bInIsDestroyable);
	void SetPassable(bool bInIsPassable);
	void SetFlyable(bool bInIsFlyable);
	void SetType(EObjectType InType);

private:
	int Health{ 1 };
	int MaxHealth{ 1 };
	int Damage{ 0 };

	bool bMovable{ false };
	bool bDestroyable{ true };
	FPersistentString HitEffect;
	bool bPassable{ true };
	bool bFlyable{ true };
	bool bIsPlayer{ false };
	bool bDestroying{ false };
	DamageSource LastDamageSource;
	int LastOverkill{ 0 };
	FPersistentString TexturePath;

	EObjectType ObjectKind;
	ETeam OwnerTeam;
	FTransientString Name;
	Vec2f Position;
	float Rotation{ 0.0f };
	Vec2f Size;
	float SizeTiles{ 0.0f };
	Vec2f Scale;
};
} // namespace game::model
