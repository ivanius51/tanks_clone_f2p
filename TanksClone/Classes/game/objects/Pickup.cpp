#include "game/objects/Pickup.h"

#include <cmath>

#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/fx/Effects.h"
#include "game/objects/Vehicle.h"
#include "game/ObjectsFactory.h"
#include "services/AudioManager.h"

namespace game
{

FPickupHandle Pickup::Create(cocos2d::Node* const InNode)
{
	FPickupHandle CurrentBonus(new Pickup());
	if (!CurrentBonus->Build())
	{
		return nullptr;
	}
	CurrentBonus->SetVisualNode(InNode);

	// Gentle pulsing so that it stands out.
	const float Scale = InNode->getScale();
	InNode->runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(
		cocos2d::ScaleTo::create(0.5f, Scale * 1.15f),
		cocos2d::ScaleTo::create(0.5f, Scale),
		nullptr)));
	return CurrentBonus;
}

bool Pickup::Build()
{
	const bool bResult = PhysicsObject::Build();
	SetType(EObjectType::Pickup);
	SetPassable(true);
	StartUpdating();
	return bResult;
}

void Pickup::Configure(const model::JsonValue::Object& InData)
{
	PhysicsObject::Configure(InData);

	if (const model::JsonValue* const Type = InData.Find("bonus_type"))
	{
		BonusKind = ParseBonusType(*Type);
	}
	Amount = DataConverter::GetInt(InData, "amount", Amount);
	BuffId = DataConverter::GetString(InData, "buff", "");
	PickupEffect = DataConverter::GetString(InData, "pickup_effect", PickupEffect);
	Lifetime = DataConverter::GetFloat(InData, "lifetime", Lifetime);
	BlinkTime = DataConverter::GetFloat(InData, "blink_time", BlinkTime);
	BlinkPeriod = std::max(0.01f, DataConverter::GetFloat(InData, "blink_period", BlinkPeriod));
}

void Pickup::SetOnCoins(const TFunction<void(int)>& InOnCoins)
{
	OnCoins = InOnCoins;
}

void Pickup::SetOnPicked(const TFunction<void()>& InOnPicked)
{
	OnPicked = InOnPicked;
}

void Pickup::Update(const float InDelta)
{
	if (!GetVisual() || IsDestroying())
	{
		return;
	}
	if (Lifetime > 0.0f)
	{
		Age += InDelta;
		if (Age >= Lifetime)
		{
			Destroy();
			return;
		}
		const bool bBlinking = Lifetime - Age < BlinkTime;
		SetVisualVisible(!bBlinking || std::fmod(Age, BlinkPeriod * 2) < BlinkPeriod);
	}

	auto Player = GameContext::GetPlayer();
	if (!Player || !IsCollidedTo(Player))
	{
		return;
	}

	switch (BonusKind)
	{
	case EBonusType::Ammo:
		Player->AddAmmo(Amount);
		break;
	case EBonusType::Repair:
		Player->Heal(Amount);
		break;
	case EBonusType::Buff:
		if (const BuffDef* Buff = GameContext::Get<BuffCatalog>().Find(BuffId))
		{
			Player->GetBuffs().Add(*Buff);
			Player->RefreshStats();
		}
		break;
	case EBonusType::Coins:
		if (OnCoins)
		{
			OnCoins(Amount);
		}
		break;
	default:
		break;
	}
	if (OnPicked)
	{
		OnPicked();
	}
	GameContext::Get<AudioManager>().Play(ids::sounds::BonusPickup);
	if (cocos2d::Node* const CurrentVisualNode = GetVisualNode())
	{
		PlayEffect(PickupEffect, GetPosition());
	}
	Destroy();
}

} // namespace game
