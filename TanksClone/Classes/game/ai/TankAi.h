#pragma once

#include "core/ObjectEnums.h"
#include "game/ai/AiSettings.h"
#include "model/ai/AiFeatureSet.h"
#include "model/ai/AiTactic.h"
#include "model/ai/CampWatch.h"
#include "model/ai/UtilityTable.h"
#include "model/base/MathTypes.h"

namespace game
{
class Vehicle;

/**
 * Drives a tank that is not controlled by the player, only through the tank's public commands, like a human would.
 * Turns across its way of travel wait until the tank reaches the middle of a cell (or is blocked),
 * so it keeps to the grid without being snapped to it. How it behaves comes from its EAiType profile in the config.
 */
class TankAi
{
public:
	TankAi(Vehicle& InOwner, EAiType InType);

	void Update(float InDelta);
	void OnBlocked();

	EAiType GetType() const;
	const TankAiSettings& GetSettings() const;
	void SetSettings(const TankAiSettings& InSettings);
	void ScaleBehaviour(float InThinkScale, float InFireRateScale, float InAimScale);
	void ApplyFeatures(const model::AiSwitches& InSwitches);
	bool HasFeature(model::AiFeature InFeature) const;
	bool IsPlayerCamping() const;
	model::AiTactic GetTactic() const;
	void ForceTactic(model::AiTactic InTactic);
	void SetLockedToBase(bool bInLocked);
	ECommandType GetLastCommand() const;
	ECommandType GetPendingCommand() const;

private:
	void ChooseDirection();
	ECommandType HeadFor(const model::Vec2f& InTarget) const;
	void TryToShoot(float InDelta);
	void ApplyPendingCommand(float InDelta);
	bool IsNearCellCenter(float InDelta) const;
	bool IsMovingVertically() const;
	void React(float InDelta);
	model::Vec2f AimPoint(const Vehicle& InPlayer) const;
	float GetHealthShare() const;
	ECommandType FakeTurn(ECommandType InCommand);
	void UpdateFakeTurn(float InDelta);
	void ForceCommand(ECommandType InCommand);
	ECommandType GuardDropMove() const;
	bool IsGroupPinner(const model::Vec2f& InPlayerPosition) const;

	Vehicle& Owner;
	EAiType Type;
	TankAiSettings Settings;
	model::UtilityTable TacticTable;
	model::UtilityTable FireTable;
	model::UtilityTable ReflexTable;
	model::UtilityTable MoveModTable;
	float ThinkTimer = 0.0f;
	ECommandType LastCommand = ECommandType::Undefined;
	ECommandType PendingCommand = ECommandType::Undefined;
	float PendingTime = 0.0f;
	float DodgeTimer = 0.0f;
	model::AiFeatureSet Features;
	model::CampWatch Camp;
	float FakeTurnTimer = 0.0f;
	ECommandType FakeTurnReturn = ECommandType::Undefined;
	model::AiTactic Tactic = model::AiTactic::Wander;
	model::AiTactic FakeTurnTactic = model::AiTactic::Wander;
	bool bLockedToBase = false;
};
} // namespace game
