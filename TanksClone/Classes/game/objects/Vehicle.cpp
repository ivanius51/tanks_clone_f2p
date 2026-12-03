#include "game/objects/Vehicle.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/GameConstants.h"
#include "core/ConfigReader.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/fx/Effects.h"
#include "game/EventReport.h"
#include "game/ObjectsFactory.h"
#include "game/fx/ShadowLayer.h"
#include "game/fx/TankTilt.h"
#include "model/combat/LobFlight.h"
#include "model/combat/ShotSide.h"
#include "model/tilemerge/TileMergeSettings.h"
#include "model/base/SimulationClock.h"
#include "services/AudioManager.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "services/SpriteLight.h"
#include "services/DisplaySettings.h"
#include "services/GroundManager.h"
#include "services/ProfileManager.h"
#include "services/ResourceManager.h"
#include "ui/CocosConvert.h"
#include "templates/TContainers.h"
#include "ui/RenderOrder.h"

namespace game
{

namespace
{
	constexpr float MuzzleDistance = TileSize * 0.6f;
	constexpr float RadiansToDegrees = 180.0f / 3.14159265358979323846f;
	constexpr int ShieldTag = 9001;
	constexpr GLubyte ShadowLayerOpacity = 255;
	const char* const TurretLayerName = "turret";
	const char* const TrackLayerNames[] = { "track_left", "track_right" };

	const TankTilt& GetTilt()
	{
		static const TankTilt Tilt(TankTiltSettings::Load());
		return Tilt;
	}
	constexpr float ShieldRadius = 25.0f; // in sprite pixels (the sprite is 32x32)
	constexpr float ShieldHitTime = 0.25f;
	constexpr float ShieldHitScale = 1.3f;
}

Vehicle::Vehicle() = default;
Vehicle::~Vehicle() = default;

FVehicleHandle Vehicle::Create(cocos2d::Node* const InNode)
{
	FVehicleHandle CurrentTank(new Vehicle());
	if (!CurrentTank->Build())
	{
		return nullptr;
	}
	CurrentTank->SetVisualNode(InNode);
	return CurrentTank;
}

bool Vehicle::Build()
{
	const bool bResult = MovableObject::Build();
	SetType(EObjectType::Vehicle);
	return bResult;
}

void Vehicle::ApplyDef(const TankDef& InDef)
{
	bUnlimitedAmmo = InDef.MaxAmmo < 0;
	Stats.SetBase(StatType::MaxHealth, static_cast<float>(GetMaxHealth()));
	Stats.SetBase(StatType::Damage, static_cast<float>(MovableObject::GetDamage()));
	Stats.SetBase(StatType::Armor, InDef.Armor);
	Stats.SetBase(StatType::Speed, GetSpeed());
	Stats.SetBase(StatType::ReloadTime, InDef.ReloadTime);
	Stats.SetBase(StatType::MaxAmmo, static_cast<float>(std::max(0, InDef.MaxAmmo)));
	Stats.SetBase(StatType::TurnSpeed, 1.0f);

	Weapons.Clear();
	LockedWeapons.Clear();
	for (const WeaponDef& Weapon : InDef.Weapons)
	{
		(Weapon.bLocked ? LockedWeapons : Weapons).PushBack(Weapon);
	}
	BurstLeft = 0;
	HitSound = InDef.HitSound;
	ArmorSound = InDef.ArmorSound;
	ExplodeSound = InDef.ExplodeSound;
	ReloadTimers.Assign(Weapons.Size(), 0.0f);
	Heat.Assign(Weapons.Size(), 0.0f);
	SinceShot.Assign(Weapons.Size(), 0.0f);
	ActiveWeapon = 0;
	ShowWeaponTurret();

	Abilities.Clear();
	AbilityDefs.Clear();
	for (const AbilityDef& CurrentDef : InDef.Abilities)
	{
		AddAbility(CurrentDef);
	}
	for (const FPersistentString CurrentId : InDef.PermanentBuffs)
	{
		AddPermanentBuff(CurrentId.View());
	}
	Phases = InDef.Phases;
	TArray<float> Thresholds;
	for (const TankPhaseDef& Phase : Phases)
	{
		Thresholds.PushBack(Phase.HealthBelow);
	}
	PhaseState.Configure(Thresholds);

	EnemyKind = InDef.EnemyKind;
	ScoreReward = InDef.ScoreReward;
	CoinReward = InDef.CoinReward;
	DropTable = InDef.DropTable;
	SplitInto = InDef.SplitInto;
	SplitCount = InDef.SplitInto.IsEmpty() ? 0 : InDef.SplitCount;
	SplitSpacingTiles = InDef.SplitSpacingTiles;
	bFrontalShield = InDef.bFrontalShield;
	RearDamageScale = InDef.RearDamageScale;
	SideHits = model::DamageState(model::SideHitSettings::FromConfig(config_refs::GetConfig(ids::configs::SideHits)), GameContext::Get<model::SimulationClock>());
	Ai.Reset(InDef.Ai != EAiType::None ? new TankAi(*this, InDef.Ai) : nullptr);
	if (Ai)
	{
		Ai->ApplyFeatures(InDef.AiFeatures);
	}

	RefreshStats();
	RestoreFull();
}

void Vehicle::AddAbility(const AbilityDef& InDef)
{
	if (auto CurrentAbility = CreateAbility(InDef.Type.View()))
	{
		AbilityDef Scaled = InDef;
		Scaled.Cooldown *= CooldownScale;
		CurrentAbility->Configure(Scaled);
		Abilities.PushBack(std::move(CurrentAbility));
		AbilityDefs.PushBack(InDef);
	}
}

void Vehicle::AddPermanentBuff(const std::string_view InId)
{
	if (const BuffDef* Buff = GameContext::Get<BuffCatalog>().Find(InId))
	{
		BuffDef Permanent = *Buff;
		Permanent.Duration = -1.0f;
		Buffs.Add(Permanent);
	}
}

bool Vehicle::HasPhases() const
{
	return !Phases.IsEmpty();
}

int Vehicle::GetPhase() const
{
	return PhaseState.GetCurrentPhase();
}

void Vehicle::SetOnPhaseCallback(const TFunction<void(Vehicle&, const TankPhaseDef&)>& InCallback)
{
	OnPhaseCallback = InCallback;
}

void Vehicle::UpdatePhases()
{
	if (Phases.IsEmpty() || IsDestroying() || GetMaxHealth() <= 0)
	{
		return;
	}
	for (const int Index : PhaseState.Update(static_cast<float>(GetHealth()) / GetMaxHealth()))
	{
		StartPhase(Phases[Index]);
	}
}

void Vehicle::StartPhase(const TankPhaseDef& InPhase)
{
	for (const AbilityDef& CurrentDef : InPhase.Abilities)
	{
		AddAbility(CurrentDef);
	}
	for (const FPersistentString CurrentId : InPhase.Buffs)
	{
		AddPermanentBuff(CurrentId.View());
	}
	RefreshStats();
	GameContext::Get<AudioManager>().Play(InPhase.Sound);
	if (OnPhaseCallback)
	{
		OnPhaseCallback(*this, InPhase);
	}
}

const StatSet& Vehicle::GetStats() const
{
	return Stats;
}

BuffSet& Vehicle::GetBuffs()
{
	return Buffs;
}

const BuffSet& Vehicle::GetBuffs() const
{
	return Buffs;
}

void Vehicle::RefreshStats()
{
	Stats.ApplyModifiers(Buffs.CollectModifiers());

	SetSpeed(Stats.Get(StatType::Speed) * SideHits.GetSpeedScale() * GroundSpeedScale);
	SetTurnSpeed(Stats.Get(StatType::TurnSpeed));
	RescaleMaxHealth(Stats.GetInt(StatType::MaxHealth));
	if (!bUnlimitedAmmo)
	{
		Ammo = std::min(Ammo, GetMaxAmmo());
	}
	UpdateShieldVisual();
}

// A translucent bubble around the tank while it is invulnerable.
void Vehicle::PlayShieldHit()
{
	auto CurrentVisualNode = GetVisualNode();
	if (!CurrentVisualNode || !CurrentVisualNode->getChildByTag(ShieldTag))
	{
		return;
	}
	const cocos2d::Vec2 Center(CurrentVisualNode->getContentSize().width / 2, CurrentVisualNode->getContentSize().height / 2);
	auto Ripple = cocos2d::DrawNode::create();
	Ripple->drawSolidCircle(Center, ShieldRadius, 0.0f, 36, cocos2d::Color4F(0.7f, 0.9f, 1.0f, 0.35f));
	Ripple->drawCircle(Center, ShieldRadius, 0.0f, 36, false, cocos2d::Color4F(1.0f, 1.0f, 1.0f, 1.0f));
	Ripple->setContentSize(CurrentVisualNode->getContentSize());
	Ripple->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
	Ripple->setPosition(Center);
	Ripple->runAction(cocos2d::Sequence::create(
		cocos2d::Spawn::createWithTwoActions(cocos2d::ScaleTo::create(ShieldHitTime, ShieldHitScale), cocos2d::FadeOut::create(ShieldHitTime)),
		cocos2d::RemoveSelf::create(), nullptr));
	CurrentVisualNode->addChild(Ripple, 11);
}

void Vehicle::UpdateBodyShadow()
{
	cocos2d::Node* const Visual = GetVisualNode();
	if (!Visual || !Visual->getParent())
	{
		return;
	}
	DepthLook& Depth = GameContext::Get<DepthLook>();
	const model::DepthLookSettings& Settings = Depth.GetSettings();
	if (!Depth.IsShadowEnabled() || Settings.GetLight().GetShadowOpacity() <= 0.0f)
	{
		if (BodyShadowNode)
		{
			BodyShadowNode->removeFromParent();
			BodyShadowNode = nullptr;
		}
		return;
	}
	cocos2d::Sprite& Hull = *static_cast<cocos2d::Sprite*>(Visual);
	if (!BodyShadowNode)
	{
		cocos2d::Sprite* const Shadow = cocos2d::Sprite::create();
		Shadow->setCascadeOpacityEnabled(true);
		Shadow->setCascadeColorEnabled(true);
		for (const char* const TrackName : TrackLayerNames)
		{
			cocos2d::Sprite* const Piece = cocos2d::Sprite::create();
			Piece->setName(TrackName);
			Piece->setAnchorPoint(cocos2d::Vec2::ZERO);
			Shadow->addChild(Piece);
		}
		Visual->getParent()->addChild(Shadow, view::cocos::GetZOrder(model::RenderLayer::GroundShadow));
		BodyShadowNode = Shadow;
	}
	cocos2d::Sprite& Shadow = *static_cast<cocos2d::Sprite*>(BodyShadowNode);
	CopyShadowSilhouette(Hull, Shadow);
	const model::Color ShadowColor = Settings.GetLight().GetShadowColor();
	Shadow.setColor(cocos2d::Color3B(ShadowColor.R, ShadowColor.G, ShadowColor.B));
	ShadowLayer& Layer = ShadowLayer::Ensure(*Visual->getParent());
	Layer.Register(Shadow, *Visual);
	Shadow.setOpacity(ShadowLayerOpacity);
	const model::DepthHeights& Heights = Settings.GetHeights();
	const model::Vec2f Fall = Settings.GetScreenShadow(Heights.GetCaster(model::DepthCaster::Hull) + Heights.GetCaster(model::DepthCaster::Turret)) * TileSize;
	Shadow.setPosition(GetPositionVec2() + cocos2d::Vec2(Fall.X, Fall.Y));
	Shadow.setRotation(Visual->getRotation());
	Shadow.setScale(Visual->getScaleX(), Visual->getScaleY());
	if (Depth.IsTiltEnabled())
	{
		Shadow.setAdditionalTransform(TankTilt::MakeSquash(Shadow.getContentSize(), Shadow.getRotation(), Settings.GetCamera().GetSquash()));
	}
	else
	{
		Shadow.setAdditionalTransform(nullptr);
	}
	Shadow.setVisible(false);
}

void Vehicle::CopyShadowSilhouette(const cocos2d::Sprite& InHull, cocos2d::Sprite& OutShadow)
{
	if (OutShadow.getSpriteFrame() != InHull.getSpriteFrame())
	{
		OutShadow.setSpriteFrame(InHull.getSpriteFrame());
	}
	OutShadow.setAnchorPoint(InHull.getAnchorPoint());
	for (const char* const TrackName : TrackLayerNames)
	{
		const cocos2d::Sprite* const Track = static_cast<const cocos2d::Sprite*>(InHull.getChildByName(TrackName));
		cocos2d::Sprite* const Piece = static_cast<cocos2d::Sprite*>(OutShadow.getChildByName(TrackName));
		if (!Piece)
		{
			continue;
		}
		Piece->setVisible(Track != nullptr);
		if (!Track)
		{
			continue;
		}
		if (Piece->getSpriteFrame() != Track->getSpriteFrame())
		{
			Piece->setSpriteFrame(Track->getSpriteFrame());
		}
		Piece->setPosition(Track->getPosition());
	}
}

void Vehicle::UpdateShieldVisual()
{
	auto CurrentVisualNode = GetVisualNode();
	if (!CurrentVisualNode)
	{
		return;
	}

	cocos2d::Node* Bubble = CurrentVisualNode->getChildByTag(ShieldTag);
	if (Buffs.IsInvulnerable() && !Bubble)
	{
		const cocos2d::Vec2 Center(CurrentVisualNode->getContentSize().width / 2, CurrentVisualNode->getContentSize().height / 2);
		auto Draw = cocos2d::DrawNode::create();
		Draw->drawSolidCircle(Center, ShieldRadius, 0.0f, 36, cocos2d::Color4F(0.35f, 0.65f, 1.0f, 0.25f));
		Draw->drawCircle(Center, ShieldRadius, 0.0f, 36, false, cocos2d::Color4F(0.65f, 0.88f, 1.0f, 0.95f));
		Draw->drawCircle(Center, ShieldRadius - 2.0f, 0.0f, 36, false, cocos2d::Color4F(0.5f, 0.8f, 1.0f, 0.5f));
		Draw->setTag(ShieldTag);
		Draw->setPosition(cocos2d::Vec2::ZERO);
		Draw->runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(
			cocos2d::ScaleTo::create(0.45f, 1.07f), cocos2d::ScaleTo::create(0.45f, 1.0f), nullptr)));
		Draw->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
		CurrentVisualNode->addChild(Draw, 10);
	}
	else if (!Buffs.IsInvulnerable() && Bubble)
	{
		Bubble->removeFromParent();
	}
}

void Vehicle::RestoreFull()
{
	Heal(GetMaxHealth());
	Ammo = bUnlimitedAmmo ? 0 : GetMaxAmmo();
}

size_t Vehicle::GetAbilityCount() const
{
	return Abilities.Size();
}

const Ability* Vehicle::GetAbility(const size_t InIndex) const
{
	return InIndex < Abilities.Size() ? Abilities[InIndex].Get() : nullptr;
}

bool Vehicle::UseAbility(const size_t InIndex)
{
	return InIndex < Abilities.Size() && !IsDestroying() && Abilities[InIndex]->Activate(*this);
}

bool Vehicle::UseSecondaryAbility()
{
	for (size_t Index = 1; Index < Abilities.Size(); ++Index)
	{
		if (Abilities[Index]->GetReadiness() >= 1.0f && UseAbility(Index))
		{
			return true;
		}
	}
	return false;
}

bool Vehicle::Shoot()
{
	return UseAbility(0);
}

void Vehicle::SetTriggerHeld(const bool bInHeld)
{
	bTriggerHeld = bInHeld;
}

bool Vehicle::IsTriggerHeld() const
{
	return bTriggerHeld;
}

bool Vehicle::EnableAutoFire(const std::string_view InWeaponId)
{
	bool bFound = false;
	for (WeaponDef& Weapon : Weapons)
	{
		if (Weapon.Id == InWeaponId)
		{
			Weapon.bAutoFire = true;
			bFound = true;
		}
	}
	return bFound;
}

bool Vehicle::CanAutoFire() const
{
	return !Weapons.IsEmpty() && GetActiveWeapon().bAutoFire;
}

bool Vehicle::Fire()
{
	auto CurrentVisualNode = GetVisualNode();
	if (!CurrentVisualNode || !HasVisualParent() || IsDestroying() || Weapons.IsEmpty() || ReloadTimers[ActiveWeapon] > 0.0f
		|| !CanFireActiveWeapon())
	{
		return false;
	}
	if (IsTurning())
	{
		bShotQueued = true;
		return false;
	}

	const WeaponDef& Weapon = GetActiveWeapon();
	if (!SpawnVolley(Weapon))
	{
		return false;
	}
	BurstLeft = std::max(0, Weapon.BurstCount - 1);
	BurstTimer = Weapon.BurstInterval;
	BurstWeapon = ActiveWeapon;

	if (Weapon.bUsesAmmo && !bUnlimitedAmmo)
	{
		--Ammo;
	}
	ReloadTimers[ActiveWeapon] = GetActiveReloadTime();
	SinceShot[ActiveWeapon] = 0.0f;
	if (Weapon.HeatShots > 0 && ++Heat[ActiveWeapon] >= Weapon.HeatShots)
	{
		Heat[ActiveWeapon] = 0.0f;
		ReloadTimers[ActiveWeapon] = std::max(ReloadTimers[ActiveWeapon], Weapon.CoolTime);
	}
	return true;
}

bool Vehicle::SpawnVolley(const WeaponDef& InWeapon)
{
	RevealTimer = ConcealRevealTime;
	auto CurrentVisualNode = GetVisualNode();
	const cocos2d::Vec2& CurrentDirection = view::cocos::ToCocos(GetDirection());
	const float Side = InWeapon.bDropsBehind ? -1.0f : 1.0f;
	const cocos2d::Vec2 Muzzle = GetPositionVec2() + CurrentDirection * (MuzzleDistance * Side);
	const float Facing = std::atan2(CurrentDirection.x, CurrentDirection.y) * RadiansToDegrees;
	const int Pellets = std::max(1, InWeapon.Pellets);

	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ Muzzle.x, Muzzle.y }));
	Overrides.InsertOrAssign("origin", model::JsonValue(model::Vec2f{ GetPositionVec2().x, GetPositionVec2().y }));
	Overrides.InsertOrAssign("damage", model::JsonValue(GetShotDamage(InWeapon)));
	Overrides.InsertOrAssign("speed_scale", model::JsonValue(static_cast<double>(BulletSpeedScale)));
	Overrides.InsertOrAssign("friendly_fire", model::JsonValue(bFriendlyFire));
	Overrides.InsertOrAssign("friendly_fire_share", model::JsonValue(static_cast<double>(FriendlyFireShare)));
	Overrides.InsertOrAssign("bullet_clash", model::JsonValue(bBulletClash));
	Overrides.InsertOrAssign("team", model::JsonValue(GetTeam() == ETeam::Player ? "Player" : (GetTeam() == ETeam::Enemy ? "Enemy" : "Neutral")));
	if (InWeapon.bLobbed)
	{
		Overrides.InsertOrAssign("lob_distance", model::JsonValue(static_cast<double>(model::LobFlight::ChooseDistance(FindFoeAhead() - MuzzleDistance,
													 InWeapon.LobMinTiles * TileSize, InWeapon.LobMaxTiles * TileSize))));
	}

	bool bSpawned = false;
	for (int Index = 0; Index < Pellets; ++Index)
	{
		const float Offset = Pellets > 1 ? InWeapon.Spread * (static_cast<float>(Index) / (Pellets - 1) - 0.5f) : 0.0f;
		Overrides.InsertOrAssign("rotation", model::JsonValue(static_cast<double>(Facing + Offset)));
		auto CurrentBullet = GameContext::Get<ObjectsFactory>().CreateFromConfig<PhysicsObject>(InWeapon.BulletConfig.View(), GetSpawnParent(), Overrides);
		if (CurrentBullet && HasBounds())
		{
			CurrentBullet->SetBounds(GetBounds());
		}
		bSpawned = bSpawned || CurrentBullet != nullptr;
	}
	if (bSpawned)
	{
		effects::EffectStyle Flash;
		Flash.Width = InWeapon.FlashWidth;
		Flash.Length = InWeapon.FlashLength;
		Flash.Speed = InWeapon.FlashSpeed;
		Flash.Tint = InWeapon.FlashTint;
		Flash.Effect = InWeapon.FlashEffect;
		Flash.LightRadius = InWeapon.FlashLightRadius;
		Flash.LightIntensity = InWeapon.FlashLightIntensity;
		Flash.bLightColor = InWeapon.bFlashLightColor;
		Flash.LightColor = InWeapon.FlashLightColor;
		Flash.bFlare = InWeapon.bFlashFlare;
		Flash.Smoke = InWeapon.FlashSmoke;
		Flash.Delay = InWeapon.FlashSmokeDelay;
		DepthLook& Depth = GameContext::Get<DepthLook>();
		const cocos2d::Vec2 FlashPoint = Depth.IsTiltEnabled()
											 ? GetTilt().ScreenMuzzle(*static_cast<cocos2d::Sprite*>(CurrentVisualNode), Muzzle, Depth.GetSettings(), TileSize)
											 : Muzzle;
		GetLook().OnShot(*this, FlashPoint, CurrentDirection, Flash);
		GameContext::Get<AudioManager>().Play(InWeapon.FireSound);
	}
	return bSpawned;
}

bool Vehicle::FireExtra(const WeaponDef& InWeapon)
{
	if (IsDestroying() || !GetVisual() || !HasVisualParent())
	{
		return false;
	}
	return SpawnVolley(InWeapon);
}

float Vehicle::FindFoeAhead() const
{
	const auto Origin = GetPosition();
	const auto Ahead = GetDirection();
	float Nearest = 0.0f;
	GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&](Vehicle& InOther)
	{
		if (&InOther == this || InOther.IsDestroying() || !InOther.GetVisual()
			|| InOther.GetTeam() == GetTeam() || InOther.GetTeam() == ETeam::Neutral)
		{
			return;
		}
		const auto Offset = InOther.GetPosition() - Origin;
		const float Along = Offset.Dot(Ahead);
		if (Along > 0.0f && std::fabs(Offset.Cross(Ahead)) <= TileSize && (Nearest <= 0.0f || Along < Nearest))
		{
			Nearest = Along;
		} 
	});
	return Nearest;
}

void Vehicle::UpdateBurst(const float InDelta)
{
	if (BurstLeft <= 0)
	{
		return;
	}
	BurstTimer -= InDelta;
	if (BurstTimer > 0.0f || IsTurning())
	{
		return;
	}
	if (BurstWeapon != ActiveWeapon || IsDestroying() || !GetVisual() || !HasVisualParent())
	{
		BurstLeft = 0;
		return;
	}
	SpawnVolley(Weapons[BurstWeapon]);
	--BurstLeft;
	BurstTimer = Weapons[BurstWeapon].BurstInterval;
}

bool Vehicle::UnlockWeapon(const std::string_view InWeaponId)
{
	const auto Found = std::find_if(LockedWeapons.begin(), LockedWeapons.end(), [InWeaponId](const WeaponDef& InWeapon)
		{ return InWeapon.Id == InWeaponId; });
	if (Found == LockedWeapons.end())
	{
		return false;
	}
	Weapons.PushBack(*Found);
	ReloadTimers.PushBack(0.0f);
	Heat.PushBack(0.0f);
	SinceShot.PushBack(0.0f);
	LockedWeapons.Erase(Found);
	return true;
}

void Vehicle::AddAmmo(const int InAmount)
{
	if (!bUnlimitedAmmo)
	{
		Ammo = std::min(GetMaxAmmo(), Ammo + InAmount);
	}
}

void Vehicle::SetAmmo(const int InAmount)
{
	if (!bUnlimitedAmmo)
	{
		Ammo = std::max(0, std::min(GetMaxAmmo(), InAmount));
	}
}

int Vehicle::GetAmmo() const
{
	return Ammo;
}

int Vehicle::GetMaxAmmo() const
{
	return bUnlimitedAmmo ? -1 : Stats.GetInt(StatType::MaxAmmo);
}

bool Vehicle::HasUnlimitedAmmo() const
{
	return bUnlimitedAmmo;
}

int Vehicle::GetArmor() const
{
	return Stats.GetInt(StatType::Armor);
}

size_t Vehicle::GetWeaponCount() const
{
	return Weapons.Size();
}

const WeaponDef& Vehicle::GetActiveWeapon() const
{
	static const WeaponDef None;
	return Weapons.IsEmpty() ? None : Weapons[ActiveWeapon];
}

size_t Vehicle::GetActiveWeaponIndex() const
{
	return ActiveWeapon;
}

bool Vehicle::SwitchWeapon()
{
	return Weapons.Size() > 1 && SelectWeapon((ActiveWeapon + 1) % Weapons.Size());
}

bool Vehicle::SelectWeapon(const size_t InIndex)
{
	if (InIndex >= Weapons.Size())
	{
		return false;
	}
	ActiveWeapon = InIndex;
	ShowWeaponTurret();
	return true;
}

void Vehicle::ShowWeaponTurret()
{
	cocos2d::Node* const Visual = GetVisualNode();
	cocos2d::Sprite* const Turret = Visual ? static_cast<cocos2d::Sprite*>(Visual->getChildByName(TurretLayerName)) : nullptr;
	if (!Turret)
	{
		return;
	}
	const std::string DefaultFrame = std::string(GetTexturePath().View()) + "_" + TurretLayerName;
	cocos2d::SpriteFrameCache* const FrameCache = cocos2d::SpriteFrameCache::getInstance();
	cocos2d::SpriteFrame* Frame = FrameCache->getSpriteFrameByName(DefaultFrame + "_" + std::string(GetActiveWeapon().Id.View()));
	if (!Frame)
	{
		Frame = FrameCache->getSpriteFrameByName(DefaultFrame);
	}
	if (Frame && Frame != Turret->getSpriteFrame())
	{
		Turret->setSpriteFrame(Frame);
	}
}

bool Vehicle::CanFireActiveWeapon() const
{
	return !GetActiveWeapon().bUsesAmmo || bUnlimitedAmmo || Ammo > 0;
}

float Vehicle::GetActiveReloadTime() const
{
	const float Own = GetActiveWeapon().ReloadTime;
	return (Own > 0.0f ? Own : Stats.Get(StatType::ReloadTime)) * GetActiveWeapon().ReloadScale * ReloadDifficulty;
}

FPersistentString Vehicle::GetDropTable() const
{
	return DropTable;
}

FPersistentString Vehicle::GetSplitInto() const
{
	return SplitInto;
}

int Vehicle::GetSplitCount() const
{
	return SplitCount;
}

float Vehicle::GetSplitSpacingTiles() const
{
	return SplitSpacingTiles;
}

int Vehicle::GetShotDamage(const WeaponDef& InWeapon) const
{
	const int BaseDamage = (InWeapon.Damage > 0 ? InWeapon.Damage : GetDamage()) + InWeapon.DamageBonus;
	return std::max(1, static_cast<int>(std::lround(BaseDamage * DamageScale)));
}

float Vehicle::GetBulletSpeedScale() const
{
	return BulletSpeedScale;
}

TankAi* Vehicle::GetAi() const
{
	return Ai.Get();
}

void Vehicle::ApplyDifficulty(const model::DifficultyDef& InMode)
{
	SetMaxHealth(static_cast<int>(std::lround(GetMaxHealth() * InMode.EnemyHealth)));
	DamageScale = std::max(0.0f, InMode.EnemyDamage);
	ReloadDifficulty = std::max(0.05f, InMode.ReloadTime);
	BulletSpeedScale = std::max(0.05f, InMode.BulletSpeed);
	bFriendlyFire = InMode.bFriendlyFire;
	FriendlyFireShare = InMode.FriendlyFireShare;
	bBulletClash = InMode.bBulletClash;
	CooldownScale = std::max(0.05f, InMode.AbilityCooldown);
	for (size_t Index = 0; Index < Abilities.Size(); ++Index)
	{
		AbilityDef Scaled = AbilityDefs[Index];
		Scaled.Cooldown *= CooldownScale;
		Abilities[Index]->Configure(Scaled);
	}
	if (Ai)
	{
		Ai->ScaleBehaviour(InMode.AiThinkTime, InMode.AiFireRate, InMode.AiAimTolerance);
		Ai->ApplyFeatures(InMode.AiFeatures);
	}
}

bool Vehicle::ImproveWeapon(const std::string_view InWeaponId, const int InDamageBonus, const float InReloadScale)
{
	bool bFound = false;
	for (TArray<WeaponDef>* const List : { &Weapons, &LockedWeapons })
	{
		for (WeaponDef& Weapon : *List)
		{
			if (Weapon.Id == InWeaponId)
			{
				Weapon.DamageBonus += InDamageBonus;
				Weapon.ReloadScale *= InReloadScale;
				bFound = true;
			}
		}
	}
	return bFound;
}

float Vehicle::GetReloadRemaining() const
{
	return ReloadTimers.IsEmpty() ? 0.0f : ReloadTimers[ActiveWeapon];
}

float Vehicle::GetReloadProgress() const
{
	const float CurrentReloadTime = GetActiveReloadTime();
	return CurrentReloadTime > 0.0f ? 1.0f - std::min(1.0f, GetReloadRemaining() / CurrentReloadTime) : 1.0f;
}

int Vehicle::GetDamage() const
{
	return Stats.GetInt(StatType::Damage);
}

EEnemyType Vehicle::GetEnemyType() const
{
	return EnemyKind;
}

int Vehicle::GetScoreReward() const
{
	return ScoreReward;
}

int Vehicle::GetCoinReward() const
{
	return CoinReward;
}

void Vehicle::ApplyDamage(const int InDamage, const ETeam InSource)
{
	if (InDamage <= 0)
	{
		return;
	}

	const bool bAbsorbed = Buffs.IsInvulnerable() || (GetArmor() > 0 && InDamage <= GetArmor());
	GameContext::Get<AudioManager>().Play(bAbsorbed ? ArmorSound : HitSound);
	if (Buffs.IsInvulnerable())
	{
		PlayShieldHit();
		return;
	}
	MovableObject::ApplyDamage(std::max(1, InDamage - GetArmor()), InSource);
}

void Vehicle::ApplyDamageFrom(const int InDamage, const ETeam InSource, const cocos2d::Vec2& InShotDirection)
{
	const model::ShotSide Side = model::ShotSideClassifier::Classify(GetDirection(), { InShotDirection.x, InShotDirection.y });
	if (Side == model::ShotSide::Front && bFrontalShield && InDamage > 0)
	{
		GameContext::Get<AudioManager>().Play(ArmorSound);
		PlayShieldHit();
		return;
	}
	events::Report("tank.hit");
	events::Report(Side == model::ShotSide::Front ? "tank.hit.front" : Side == model::ShotSide::Back ? "tank.hit.back"
																									 : "tank.hit.side");
	if (GetTeam() == ETeam::Player)
	{
		events::Report("player.hit");
	}
	const float Scale = Side == model::ShotSide::Back ? RearDamageScale : 1.0f;
	const int HealthBefore = GetHealth();
	ApplyDamage(static_cast<int>(std::round(InDamage * Scale)), InSource);
	if (GetHealth() < HealthBefore)
	{
		GetLook().AddHit(*this, InShotDirection);
		if (Side == model::ShotSide::Side)
		{
			SideHits.OnSideHit(HealthBefore - GetHealth(), GetMaxHealth());
			RefreshStats();
		}
	}
}

bool Vehicle::HasFrontalShield() const
{
	return bFrontalShield;
}

void Vehicle::OnCommandReceived(const GameCommand& InCommand)
{
	switch (InCommand.GetType())
	{
	case ECommandType::Shoot:
		Shoot();
		break;
	case ECommandType::StartFiring:
		SetTriggerHeld(true);
		Shoot();
		break;
	case ECommandType::StopFiring:
		SetTriggerHeld(false);
		break;
	case ECommandType::UseAbility:
		UseSecondaryAbility();
		break;
	case ECommandType::SwitchWeapon:
		SwitchWeapon();
		break;
	default:
		MovableObject::OnCommandReceived(InCommand);
		break;
	}
}

bool Vehicle::IsBlockedByGround(const cocos2d::Vec2& InPosition) const
{
	const GroundManager& Ground = GameContext::Get<GroundManager>();
	const auto IsBlockedAt = [this, &Ground](const float InX, const float InY)
	{
		const model::GroundEffect Effect = Ground.GetEffectAt(InX, InY);
		return Effect.bBlocksMovement && !Buffs.Has(Effect.PassBuff.View());
	};
	const cocos2d::Vec2 Current = GetVisual() ? GetPositionVec2() : InPosition;
	return IsBlockedAt(InPosition.x, InPosition.y) && !IsBlockedAt(Current.x, Current.y);
}

void Vehicle::UpdateGround()
{
	const cocos2d::Vec2 Position = GetVisual() ? GetPositionVec2() : cocos2d::Vec2::ZERO;
	const model::GroundEffect Effect = GameContext::Get<GroundManager>().GetEffectAt(Position.x, Position.y);
	bOnMarklessGround = !Effect.bLeavesMarks;
	if (Effect.SpeedScale != GroundSpeedScale)
	{
		GroundSpeedScale = Effect.SpeedScale;
		RefreshStats();
	}
	ConcealSightTiles = Effect.ConcealSightTiles;
	ConcealOpacity = Effect.ConcealOpacity;
	ConcealRevealTime = Effect.ConcealRevealTime;
}

void Vehicle::UpdateConcealment(const float InDelta)
{
	RevealTimer = std::max(0.0f, RevealTimer - InDelta);
	const bool bConceal = IsConcealed();
	auto CurrentVisualNode = GetVisualNode();
	if (bConceal == bConcealApplied || !CurrentVisualNode)
	{
		return;
	}
	bConcealApplied = bConceal;
	SetVisualOpacity(bConceal ? ConcealOpacity : 1.0f);
}

void Vehicle::UpdateLight(cocos2d::Sprite& InHull) const
{
	SpriteLight& Light = GameContext::Get<SpriteLight>();
	Light.Apply(InHull, InHull.getRotation());
	if (auto* const Turret = static_cast<cocos2d::Sprite*>(InHull.getChildByName(TurretLayerName)))
	{
		Light.Apply(*Turret, InHull.getRotation() + Turret->getRotation());
	}
}

void Vehicle::Update(const float InDelta)
{
	MovableObject::Update(InDelta);
	UpdateBodyShadow();
	if (cocos2d::Node* const Visual = GetVisualNode(); Visual && Visual->getChildByName(TurretLayerName))
	{
		cocos2d::Sprite& Hull = *static_cast<cocos2d::Sprite*>(Visual);
		DepthLook& Depth = GameContext::Get<DepthLook>();
		if (Depth.IsTiltEnabled())
		{
			GetTilt().Update(Hull, Depth.GetSettings(), TileSize);
		}
		else if (Hull.getChildByName("tilt_wall_hull"))
		{
			GetTilt().Clear(Hull);
		}
		UpdateLight(Hull);
	}
	UpdateGround();
	UpdateConcealment(InDelta);

	for (size_t Index = 0; Index < Heat.Size(); ++Index)
	{
		const WeaponDef& Weapon = Weapons[Index];
		SinceShot[Index] += InDelta;
		if (Weapon.HeatShots > 0 && SinceShot[Index] > Weapon.CoolDelay)
		{
			Heat[Index] = std::max(0.0f, Heat[Index] - InDelta * Weapon.HeatShots / std::max(Weapon.CoolTime, 0.01f));
		}
	}
	for (float& CurrentTimer : ReloadTimers)
	{
		CurrentTimer = std::max(0.0f, CurrentTimer - InDelta);
	}
	UpdateBurst(InDelta);
	UpdatePhases();
	if (bFrozen)
	{
		GetLook().Update(*this);
		return;
	}
	for (auto& CurrentAbility : Abilities)
	{
		CurrentAbility->Update(*this, InDelta);
	}
	if (bTriggerHeld && CanAutoFire())
	{
		Shoot();
	}
	const bool bSideHitsChanged = SideHits.Update();
	if (Buffs.Update(InDelta) || bSideHitsChanged)
	{
		RefreshStats();
	}
	if (Ai && !bAiSuspended)
	{
		Ai->Update(InDelta);
	}
	GetLook().Update(*this);
}

TankLook& Vehicle::GetLook()
{
	if (!Look)
	{
		Look = MakeUnique<TankLook>(TankLookSettings::Load());
	}
	return *Look;
}

void Vehicle::SetFriendlyFire(const bool bInFriendlyFire)
{
	bFriendlyFire = bInFriendlyFire;
}

void Vehicle::SetBulletClash(const bool bInClash)
{
	bBulletClash = bInClash;
}

bool Vehicle::IsImmobilized() const
{
	return SideHits.IsImmobilized();
}

void Vehicle::SetFrozen(const bool bInFrozen)
{
	bFrozen = bInFrozen;
}

void Vehicle::SetAiSuspended(const bool bInSuspended)
{
	bAiSuspended = bInSuspended;
}

bool Vehicle::IsAiSuspended() const
{
	return bAiSuspended;
}

void Vehicle::OnTurnFinished()
{
	MovableObject::OnTurnFinished();
	if (bShotQueued)
	{
		bShotQueued = false;
		Shoot();
	}
}

bool Vehicle::IsShotQueued() const
{
	return bShotQueued;
}

void Vehicle::OnBlocked()
{
	MovableObject::OnBlocked();
	if (Ai && !bAiSuspended)
	{
		Ai->OnBlocked();
	}
}

void Vehicle::OnKilled()
{
	if (BodyShadowNode)
	{
		BodyShadowNode->removeFromParent();
		BodyShadowNode = nullptr;
	}
	if (auto CurrentVisualNode = GetVisualNode())
	{
		PlayExplosion(GetPosition(), true);
		GetLook().PlayDestroyed(*this);
	}
	GameContext::Get<AudioManager>().Play(ExplodeSound);
}

} // namespace game
