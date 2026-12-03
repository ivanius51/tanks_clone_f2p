#pragma once

#include "core/ObjectEnums.h"
#include "game/ai/AiSettings.h"

namespace game::model
{
struct Vec2f;
}

namespace game
{
class Vehicle;

/**
 * A stand-in for the human player, used by the automatic level tests. Every frame it drives the player's tank
 * through the same commands a human would give: it heads for the nearest enemy, lines up with it, fires,
 * and uses its skills when enemies are close. Out of shells it switches to a gun that needs none, and back when
 * shells are picked up.
 */
class PlayerBot
{
public:
	PlayerBot();

	void Update(float InDelta);
	bool HasUsedFreeWeapon() const;
	ECommandType GetLastMove() const;
	const PlayerBotSettings& GetSettings() const;
	void SetSettings(const PlayerBotSettings& InSettings);

private:
	void Think();
	void ChooseWeapon(Vehicle& InPlayer);
	void ShootWhenLinedUp(Vehicle& InPlayer);
	ECommandType ChooseMoveTowards(const Vehicle& InPlayer, const model::Vec2f& InDelta) const;
	ECommandType ChooseMoveWithoutEnemies(const Vehicle& InPlayer) const;
	void GiveMove(Vehicle& InPlayer, ECommandType InMove);

	PlayerBotSettings Settings;
	float ThinkTimer = 0.0f;
	float BlockedTimer = 0.0f;
	bool bUsedFreeWeapon = false;
	ECommandType LastMove = ECommandType::Undefined;
};
} // namespace game
