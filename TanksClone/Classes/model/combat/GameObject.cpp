#include "model/combat/GameObject.h"

#include <algorithm>

#include "model/base/MathTypes.h"
#include "core/ObjectEnums.h"

namespace game::model
{
GameObject::GameObject()
	: LastDamageSource(ETeam::Neutral)
	, ObjectKind(EObjectType::Undefined)
	, OwnerTeam(ETeam::Neutral)
	, Scale(Vec2f::One())
{
}

void GameObject::Configure(const JsonValue::Object& InData)
{
	if (const JsonValue* const TexturePathValue = InData.Find("texture_path"))
	{
		TexturePath = FPersistentString{ TexturePathValue->AsString() };
	}

	if (const JsonValue* const PositionValue = InData.Find("position"); PositionValue && PositionValue->IsArray() && PositionValue->GetArray().Size() >= 2)
	{
		Position = Vec2f(PositionValue->GetArray()[0].AsFloat(), PositionValue->GetArray()[1].AsFloat());
	}
	if (const JsonValue* const RotationValue = InData.Find("rotation"); RotationValue && RotationValue->IsNumber())
	{
		Rotation = RotationValue->AsFloat();
	}

	if (const JsonValue* const ScaleValue = InData.Find("scale"))
	{
		if (ScaleValue->IsNumber())
		{
			Scale = Vec2f(ScaleValue->AsFloat(), ScaleValue->AsFloat());
		}
		else if (ScaleValue->IsArray() && ScaleValue->GetArray().Size() >= 2)
		{
			Scale = Vec2f(ScaleValue->GetArray()[0].AsFloat(), ScaleValue->GetArray()[1].AsFloat());
		}
	}

	if (const JsonValue* const SizeTilesValue = InData.Find("size_tiles"); SizeTilesValue && SizeTilesValue->IsNumber())
	{
		SizeTiles = SizeTilesValue->AsFloat();
	}

	if (const JsonValue* const HealthValue = InData.Find("health"))
	{
		SetMaxHealth(HealthValue->AsInt());
	}

	if (const JsonValue* const DamageValue = InData.Find("damage"))
	{
		SetDamage(DamageValue->AsInt());
	}

	if (const JsonValue* const DestroyableValue = InData.Find("destroyable"))
	{
		SetDestroyable(DestroyableValue->AsBool(IsDestroyable()));
	}
	if (const JsonValue* const HitEffectValue = InData.Find("hit_effect"))
	{
		HitEffect = FPersistentString{ HitEffectValue->AsString(HitEffect.View()) };
	}

	if (const JsonValue* const TeamValue = InData.Find("team"))
	{
		SetTeam(ParseTeam(*TeamValue));
	}
}

Vec2f GameObject::GetDisplaySize(const float InTileSize) const
{
	return SizeTiles > 0.0f ? Vec2f(SizeTiles * InTileSize, SizeTiles * InTileSize) : Vec2f(Size.X * Scale.X, Size.Y * Scale.Y);
}

Vec2f GameObject::ComputeFitScale(const Vec2f& InContent, const float InTileSize) const
{
	if (SizeTiles <= 0.0f || InContent.X <= 0.0f || InContent.Y <= 0.0f)
	{
		return Scale;
	}
	return Vec2f(SizeTiles * InTileSize / InContent.X, SizeTiles * InTileSize / InContent.Y);
}

FPersistentString GameObject::GetHitEffect() const
{
	return HitEffect;
}

int GameObject::GetHealth() const
{
	return Health;
}

int GameObject::GetMaxHealth() const
{
	return MaxHealth;
}

int GameObject::GetDamage() const
{
	return Damage;
}

bool GameObject::IsMovable() const
{
	return bMovable;
}

bool GameObject::IsDestroyable() const
{
	return bDestroyable;
}

bool GameObject::IsPassable() const
{
	return bPassable;
}

bool GameObject::IsFlyable() const
{
	return bFlyable;
}

bool GameObject::IsPlayer() const
{
	return bIsPlayer;
}

void GameObject::SetPlayer(const bool bInIsPlayer)
{
	bIsPlayer = bInIsPlayer;
}

FTransientString GameObject::GetName() const
{
	return Name;
}

void GameObject::SetName(const std::string_view InName)
{
	Name = FTransientString{ InName };
}

EObjectType GameObject::GetType() const
{
	return ObjectKind;
}

ETeam GameObject::GetTeam() const
{
	return OwnerTeam;
}

void GameObject::SetTeam(const ETeam InTeam)
{
	OwnerTeam = InTeam;
}

const Vec2f& GameObject::GetPosition() const
{
	return Position;
}

void GameObject::SetPosition(const Vec2f& InPosition)
{
	Position = InPosition;
}

float GameObject::GetRotation() const
{
	return Rotation;
}

void GameObject::SetRotation(const float InRotation)
{
	Rotation = InRotation;
}

GameObject::EDamageResult GameObject::ApplyDamage(const int InDamage, const DamageSource InSource)
{
	if (bDestroying || !bDestroyable || InDamage <= 0)
	{
		return EDamageResult::Ignored;
	}

	LastDamageSource = InSource;
	LastOverkill = std::max(0, InDamage - Health);
	Health = std::max(0, Health - InDamage);
	return Health == 0 ? EDamageResult::Killed : EDamageResult::Damaged;
}

DamageSource GameObject::GetLastDamageSource() const
{
	return LastDamageSource;
}

int GameObject::GetLastOverkill() const
{
	return LastOverkill;
}

FPersistentString GameObject::GetTexturePath() const
{
	return TexturePath;
}

void GameObject::Heal(const int InAmount)
{
	if (!bDestroying && InAmount > 0)
	{
		Health = std::min(MaxHealth, Health + InAmount);
	}
}

void GameObject::SetHealth(const int InHealth)
{
	if (!bDestroying)
	{
		Health = std::clamp(InHealth, 1, MaxHealth);
	}
}

bool GameObject::BeginDestroy()
{
	if (bDestroying)
	{
		return false;
	}
	bDestroying = true;
	return true;
}

bool GameObject::IsDestroying() const
{
	return bDestroying;
}

void GameObject::RescaleMaxHealth(const int InMaxHealth)
{
	const int NewMax{ std::max(1, InMaxHealth) };
	if (NewMax > MaxHealth)
	{
		Health += NewMax - MaxHealth;
	}
	MaxHealth = NewMax;
	Health = std::min(Health, MaxHealth);
}

void GameObject::SetMaxHealth(const int InHealth)
{
	MaxHealth = std::max(1, InHealth);
	Health = MaxHealth;
}

void GameObject::SetDamage(const int InDamage)
{
	Damage = InDamage;
}

void GameObject::SetMovable(const bool bInIsMovable)
{
	bMovable = bInIsMovable;
}

void GameObject::SetDestroyable(const bool bInIsDestroyable)
{
	bDestroyable = bInIsDestroyable;
}

void GameObject::SetPassable(const bool bInIsPassable)
{
	bPassable = bInIsPassable;
}

void GameObject::SetFlyable(const bool bInIsFlyable)
{
	bFlyable = bInIsFlyable;
}

void GameObject::SetType(const EObjectType InType)
{
	ObjectKind = InType;
}
} // namespace game::model
