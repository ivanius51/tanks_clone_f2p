#include "game/objects/GameObject.h"

#include <algorithm>

#include "core/DataConverter.h"

namespace game
{

namespace
{
	constexpr const char* UpdateScheduleKey = "GAME_OBJECT_UPDATE";
}

void GameObject::Configure(const model::JsonValue::Object& InData)
{
	if ( const model::JsonValue* const TexturePathValue = InData.Find("texture_path") )
	{
		this->TexturePath = FPersistentString{ TexturePathValue->AsString() };
	}

	if ( const model::JsonValue* const HealthValue = InData.Find("health") )
	{
		SetMaxHealth(HealthValue->AsInt());
	}

	if ( const model::JsonValue* const DamageValue = InData.Find("damage") )
	{
		SetDamage(DamageValue->AsInt());
	}

	SetDestroyable(DataConverter::GetBool(InData, "destroyable", IsDestroyable()));
	HitEffect = FPersistentString{ DataConverter::GetString(InData, "hit_effect", HitEffect.View()) };

	if ( const model::JsonValue* const Team = InData.Find("team") )
	{
		SetTeam(ParseTeam(*Team));
	}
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

void GameObject::SetName(std::string_view InName)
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

cocos2d::Node* GameObject::GetVisualNode() const
{
	return VisualNode;
}

void GameObject::SetOnDestroyCallback(const TFunction<void(GameObject*)>& InOnDestroyCallback)
{
	OnDestroyCallback = InOnDestroyCallback;
}

void GameObject::SetOnKilledCallback(const TFunction<void(GameObject&)>& InOnKilledCallback)
{
	OnKilledCallback = InOnKilledCallback;
}

void GameObject::ApplyDamage(const int InDamage, const ETeam InSource)
{
	if ( bDestroying || !bDestroyable || InDamage <= 0 )
	{
		return;
	}

	LastDamageSource = InSource;
	LastOverkill = std::max(0, InDamage - Health);
	Health = std::max(0, Health - InDamage);
	OnDamaged(InDamage);

	if ( Health == 0 )
	{
		Kill();
	}
}

ETeam GameObject::GetLastDamageSource() const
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

void GameObject::Kill()
{
	OnKilled();
	if ( OnKilledCallback )
	{
		OnKilledCallback(*this);
	}
	Destroy();
}

void GameObject::Heal(const int InAmount)
{
	if ( !bDestroying && InAmount > 0 )
	{
		Health = std::min(MaxHealth, Health + InAmount);
	}
}

void GameObject::SetHealth(const int InHealth)
{
	if ( !bDestroying )
	{
		Health = std::clamp(InHealth, 1, MaxHealth);
	}
}

void GameObject::Destroy()
{
	if ( bDestroying )
	{
		return;
	}
	bDestroying = true;
	OnDestroying();

	if ( !VisualNode )
	{
		return;
	}

	// Removing the node deletes this object (see onDestroy), so do it later and
	// keep the node alive until then.
	cocos2d::Node* CurrentVisualNode = VisualNode;
	CurrentVisualNode->retain();
	CurrentVisualNode->setVisible(false);
	cocos2d::Director::getInstance()->getScheduler()->performFunctionInCocosThread([CurrentVisualNode]()
	{
		CurrentVisualNode->removeFromParent();
		CurrentVisualNode->release();
	});
}

bool GameObject::IsDestroying() const
{
	return bDestroying;
}

void GameObject::OnCommandReceived(const GameCommand& /*InCommand*/)
{
}

void GameObject::RescaleMaxHealth(const int InMaxHealth)
{
	const int NewMax = std::max(1, InMaxHealth);
	if ( NewMax > MaxHealth )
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

void GameObject::SetVisualNode(cocos2d::Node* const InVisualNode)
{
	if ( InVisualNode )
	{
		InVisualNode->retain();
	}
	if ( VisualNode )
	{
		VisualNode->release();
	}
	VisualNode = InVisualNode;
	if ( VisualNode )
	{
		// The object dies together with its node leaving the scene.
		VisualNode->setOnExitCallback([this]() { OnDestroy(); });
	}
}

GameObject::~GameObject()
{
	// An object deleted without its node leaving the scene (OnDestroy never ran) must not stay scheduled.
	if ( cocos2d::Director* const Director = cocos2d::Director::getInstance() )
	{
		Director->getScheduler()->unschedule(UpdateScheduleKey, this);
	}
	if ( VisualNode )
	{
		VisualNode->setOnExitCallback(nullptr);
		VisualNode->release();
	}
}

void GameObject::StartUpdating()
{
	cocos2d::Director::getInstance()->getScheduler()->schedule(
		[this](const float InDelta)
		{
			// A node that never entered the running scene (added to one already replaced) gets no exit to stop this.
			if ( !bDestroying && VisualNode && VisualNode->isRunning() )
			{
				Update(InDelta);
			}
		},
		this, 0.0f, CC_REPEAT_FOREVER, 0.0f, false, UpdateScheduleKey
	);
}

void GameObject::Update(float /*InDelta*/)
{
}

void GameObject::OnDamaged(int /*InDamage*/)
{
}

void GameObject::OnKilled()
{
}

void GameObject::OnDestroying()
{
}

void GameObject::OnDestroy()
{
	// Without this the scheduler would keep calling Update() on a deleted object.
	cocos2d::Director::getInstance()->getScheduler()->unschedule(UpdateScheduleKey, this);

	// The callback usually makes its owner delete this object, so it must not
	// be a member that is still executing when that happens.
	auto CurrentCallback = std::move(OnDestroyCallback);
	OnDestroyCallback = nullptr;
	if ( CurrentCallback )
	{
		CurrentCallback(this);
	}
}

} // namespace game
