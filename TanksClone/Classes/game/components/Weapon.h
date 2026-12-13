#pragma once

#include <string>

#include "model/base/MathTypesFwd.h"

#include "model/base/ResourceId.h"

namespace game
{
/** One gun of a tank, from the "weapons" list of its config. */
struct WeaponDef
{
	FPersistentString Id;
	FPersistentString NameKey;
	FPersistentString Icon;
	FPersistentString BulletConfig;
	float ReloadTime{ 0.0f };
	int Damage{ 0 };
	int DamageBonus{ 0 };
	float ReloadScale{ 1.0f };
	bool bUsesAmmo{ true };
	int Pellets{ 1 };
	float Spread{ 0.0f };
	int BurstCount{ 1 };
	float BurstInterval{ 0.0f };
	bool bDropsBehind{ false };
	bool bLobbed{ false };
	float LobMinTiles{ 2.0f };
	float LobMaxTiles{ 8.0f };
	bool bLocked{ false };
	int HeatShots{ 0 };
	float CoolTime{ 0.0f };
	float CoolDelay{ 0.3f };
	bool bAutoFire{ false };
	model::ResourceId FireSound;
	float FlashWidth{ 1.0f };
	float FlashLength{ 1.0f };
	float FlashSpeed{ 1.0f };
	model::Color FlashTint;
	FPersistentString FlashEffect;
	float FlashLightRadius{ 1.0f };
	float FlashLightIntensity{ 1.0f };
	bool bFlashLightColor{ false };
	model::Color FlashLightColor;
	bool bFlashFlare{ true };
	FPersistentString FlashSmoke;
	float FlashSmokeDelay{ 0.0f };
};
} // namespace game
