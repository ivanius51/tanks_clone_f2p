#pragma once

#include "model/ai/UtilityTable.h"

#include "core/ObjectEnums.h"
#include "game/ai/AiSettings.h"
#include "model/base/ConfigNode.h"
#include "model/base/ResourceId.h"

namespace game
{
/** The only place that knows the layout of the AI configs; game code gets plain settings. */
class AiSettingsLoader
{
public:
	static TankAiSettings LoadTankAi(EAiType InType);
	static model::UtilityTable LoadPlayerBotPickupTable();
	/** One table (utility, move, ability, weapon, escape, target) of a saved bot preset, a file that holds all of them. */
	static model::UtilityTable LoadBotPresetTable(const model::ResourceId& InPreset, std::string_view InKey);
	static PlayerBotSettings LoadPlayerBot();
	/** The scored decision table of the bot (configs/balance/ai/player_bot_utility.json). */
	static model::UtilityTable LoadPlayerBotTable();
	/** The bot's move choice table (configs/balance/ai/player_bot_move.json). */
	static model::UtilityTable LoadPlayerBotMoveTable();
	static model::UtilityTable LoadPlayerBotAbilityTable();
	static model::UtilityTable LoadPlayerBotWeaponTable();
	/** The enemy tactic table (configs/balance/ai/enemy_tactics.json): which tactic wins, by priority and conditions. */
	static model::UtilityTable LoadEnemyTacticTable();
	static model::UtilityTable LoadEnemyFireTable();
	static model::UtilityTable LoadEnemyReflexTable();
	static model::UtilityTable LoadPlayerBotTargetTable();
	static model::UtilityTable LoadPlayerBotEscapeTable();
	static model::UtilityTable LoadEnemyMoveModTable();

	static TankAiSettings ReadTankAi(const model::IConfigNode& InNode);
	static PlayerBotSettings ReadPlayerBot(const model::IConfigNode& InNode);
};
} // namespace game
