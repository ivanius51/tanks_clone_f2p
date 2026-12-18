#pragma once

#include "model/base/ResourceId.h"
#include "templates/TStoredString.h"

namespace game::model
{
/** One entry of the "abilities" list of a tank config. */
struct AbilityDef
{
	FPersistentString Type;
	FPersistentString BuffId;
	/** Input action that uses this ability; empty for the common ability button, which the AI uses too. */
	FPersistentString Button;
	/** Not usable until an upgrade unlocks it. */
	bool bLocked{ false };
	float Cooldown{ 10.0f };
	ResourceId ActivateSound;
	FPersistentString StunBuffId;
	float Duration{ 1.0f };
	float StunTime{ 1.5f };
	int ContactDamage{ 3 };
	float RangeTiles{ 6.0f };
	int HealAmount{ 2 };
	int MaxTargets{ 2 };
	FPersistentString BulletConfig;
	int ShotDamage{ 0 };
	float FadeTime{ 0.4f };
	float HiddenOpacity{ 0.1f };
};
} // namespace game::model
