#pragma once

#include <array>
#include <string_view>

#include "model/base/ResourceId.h"

namespace game::ids
{
namespace sounds
{
	inline constexpr model::ResourceId PlayerShot{ "sfx.player_shot" };
	inline constexpr model::ResourceId HitWall{ "sfx.hit_wall" };
	inline constexpr model::ResourceId HitArmor{ "sfx.hit_armor" };
	inline constexpr model::ResourceId EnemyExplode{ "sfx.enemy_explode" };
	inline constexpr model::ResourceId PlayerExplode{ "sfx.player_explode" };
	inline constexpr model::ResourceId BonusPickup{ "sfx.bonus_pickup" };
	inline constexpr model::ResourceId GameOver{ "sfx.game_over" };
	inline constexpr model::ResourceId LevelComplete{ "sfx.level_complete" };
	inline constexpr model::ResourceId Pause{ "sfx.pause" };
	inline constexpr model::ResourceId LevelStart{ "sfx.level_start" };
	inline constexpr model::ResourceId WallBreak{ "sfx.wall_break" };
	inline constexpr model::ResourceId BossExplode{ "sfx.boss_explode" };
	inline constexpr model::ResourceId UiClick{ "sfx.ui_click" };
	inline constexpr model::ResourceId UiMove{ "sfx.ui_move" };

	inline constexpr std::array<model::ResourceId, 14> All = {
		PlayerShot, HitWall, HitArmor, EnemyExplode, PlayerExplode, BonusPickup,
		GameOver, LevelComplete, Pause, LevelStart, WallBreak, BossExplode, UiClick, UiMove
	};
}

namespace fonts
{
	inline constexpr model::ResourceId Decorative{ "font.decorative" };
	inline constexpr model::ResourceId Plain{ "font.plain" };

	inline constexpr std::array<model::ResourceId, 2> All = { Decorative, Plain };
}

namespace images
{
	inline constexpr model::ResourceId MenuBackground{ "image.menu_background" };

	/** Settings previews: "image.preview_s<art style>" for pixel art, "image.preview_s<art style>_q<quality>" for the merged styles. */
	inline constexpr std::array<model::ResourceId, 9> Previews = {
		model::ResourceId{ "image.preview_s0" },
		model::ResourceId{ "image.preview_s1_q0" },
		model::ResourceId{ "image.preview_s1_q1" },
		model::ResourceId{ "image.preview_s1_q2" },
		model::ResourceId{ "image.preview_s1_q3" },
		model::ResourceId{ "image.preview_s2_q0" },
		model::ResourceId{ "image.preview_s2_q1" },
		model::ResourceId{ "image.preview_s2_q2" },
		model::ResourceId{ "image.preview_s2_q3" },
	};

	inline constexpr std::array<model::ResourceId, 10> All = { MenuBackground,
		Previews[0],
		Previews[1],
		Previews[2],
		Previews[3],
		Previews[4],
		Previews[5],
		Previews[6],
		Previews[7],
		Previews[8] };
}

namespace configs
{
	inline constexpr model::ResourceId PlayerTank{ "cfg.player_tank" };
	inline constexpr model::ResourceId AllyTank{ "cfg.ally_tank" };
	inline constexpr model::ResourceId Bullet{ "cfg.bullet" };
	inline constexpr model::ResourceId BonusAmmo{ "cfg.bonus_ammo" };
	inline constexpr model::ResourceId BonusRepair{ "cfg.bonus_repair" };
	inline constexpr model::ResourceId Upgrades{ "cfg.upgrades" };
	inline constexpr model::ResourceId Achievements{ "cfg.achievements" };
	inline constexpr model::ResourceId DeathPenalty{ "cfg.death_penalty" };
	inline constexpr model::ResourceId TileMerge{ "cfg.tile_merge" };
	inline constexpr model::ResourceId RenderLayers{ "cfg.render_layers" };
	inline constexpr model::ResourceId Difficulty{ "cfg.difficulty" };
	inline constexpr model::ResourceId Drops{ "cfg.drops" };
	inline constexpr model::ResourceId WallBrick{ "cfg.wall_brick" };
	inline constexpr model::ResourceId WallStone{ "cfg.wall_stone" };
	inline constexpr model::ResourceId WallBase{ "cfg.wall_base" };
	inline constexpr model::ResourceId TankLook{ "cfg.tank_look" };
	inline constexpr model::ResourceId DepthLook{ "cfg.depth_look" };
	inline constexpr model::ResourceId LightEditor{ "cfg.light_editor" };
	inline constexpr model::ResourceId EffectEditor{ "cfg.effect_editor" };
	inline constexpr model::ResourceId Effects{ "cfg.effects" };
	inline constexpr model::ResourceId Weather{ "cfg.weather" };
	inline constexpr model::ResourceId WallWood{ "cfg.wall_wood" };
	inline constexpr model::ResourceId Input{ "cfg.input" };
	inline constexpr model::ResourceId Crate{ "cfg.crate" };
	inline constexpr model::ResourceId FuelBarrel{ "cfg.fuel_barrel" };
	inline constexpr model::ResourceId TankWreck{ "cfg.tank_wreck" };
	inline constexpr model::ResourceId LevelMine{ "cfg.level_mine" };
	inline constexpr model::ResourceId LevelWreck{ "cfg.level_wreck" };
	inline constexpr model::ResourceId DecorBlock{ "cfg.decor_block" };
	inline constexpr model::ResourceId Music{ "cfg.music" };
	inline constexpr model::ResourceId LevelLegend{ "cfg.level_legend" };
	inline constexpr model::ResourceId Campaign{ "cfg.campaign" };
	inline constexpr model::ResourceId Buffs{ "cfg.buffs" };
	inline constexpr model::ResourceId Display{ "cfg.display" };
	inline constexpr model::ResourceId FrameSizes{ "cfg.frame_sizes" };
	inline constexpr model::ResourceId Background{ "cfg.background" };
	inline constexpr model::ResourceId Credits{ "cfg.credits" };
	inline constexpr model::ResourceId TankAi{ "cfg.ai.tank_ai" };
	inline constexpr model::ResourceId PlayerBot{ "cfg.ai.player_bot" };
	inline constexpr model::ResourceId BotShieldTank{ "cfg.ai.bot_shield_tank" };
	inline constexpr model::ResourceId PlayerBotUtility{ "cfg.ai.player_bot_utility" };
	inline constexpr model::ResourceId PlayerBotAbility{ "cfg.ai.player_bot_ability" };
	inline constexpr model::ResourceId PlayerBotWeapon{ "cfg.ai.player_bot_weapon" };
	inline constexpr model::ResourceId EnemyTactics{ "cfg.ai.enemy_tactics" };
	inline constexpr model::ResourceId EnemyFire{ "cfg.ai.enemy_fire" };
	inline constexpr model::ResourceId EnemyMoveMod{ "cfg.ai.enemy_move_mod" };
	inline constexpr model::ResourceId PlayerBotEscape{ "cfg.ai.player_bot_escape" };
	inline constexpr model::ResourceId PlayerBotTarget{ "cfg.ai.player_bot_target" };
	inline constexpr model::ResourceId EnemyReflex{ "cfg.ai.enemy_reflex" };
	inline constexpr model::ResourceId PlayerBotMove{ "cfg.ai.player_bot_move" };
	inline constexpr model::ResourceId PlayerBotPickup{ "cfg.ai.player_bot_pickup" };
	/** Names the actions and inputs the decision tables know; only the table editor reads it. */
	inline constexpr model::ResourceId UtilityCatalog{ "cfg.ai.utility_catalog" };
	inline constexpr model::ResourceId EditorPalette{ "cfg.editor_palette" };
	inline constexpr model::ResourceId Languages{ "cfg.languages" };
	inline constexpr model::ResourceId LayoutWidgets{ "cfg.ui.widgets" };
	inline constexpr model::ResourceId UiScreenLayout{ "cfg.ui.screen_layout" };
	inline constexpr model::ResourceId UiHud{ "cfg.ui.hud" };
	inline constexpr model::ResourceId UiEditor{ "cfg.ui.editor" };
	inline constexpr model::ResourceId UiSplash{ "cfg.ui.splash" };
	inline constexpr model::ResourceId Galleries{ "cfg.test.galleries" };
	inline constexpr model::ResourceId TankStates{ "cfg.tank_states" };
	inline constexpr model::ResourceId EditorDev{ "cfg.editor_dev" };
	inline constexpr model::ResourceId TankCorpse{ "cfg.tank_corpse" };
	inline constexpr model::ResourceId MusicRules{ "cfg.music_rules" };
	inline constexpr model::ResourceId UpgradeTree{ "cfg.upgrade_tree" };
	inline constexpr model::ResourceId BuffLooks{ "cfg.buff_looks" };

	inline constexpr std::array<model::ResourceId, 64> All = {
		PlayerTank, AllyTank, Bullet, BonusAmmo, BonusRepair, Upgrades, Achievements, DeathPenalty, TileMerge, RenderLayers, Difficulty, Drops, WallBrick, WallStone, WallWood, WallBase, TankLook, Effects, Input, Crate, FuelBarrel, TankWreck, LevelMine, LevelWreck, Music, LevelLegend, Campaign,
		Buffs, Display, FrameSizes, Background, Credits, TankAi, PlayerBot, BotShieldTank, PlayerBotUtility, PlayerBotMove, PlayerBotPickup, EnemyFire, EnemyReflex, PlayerBotTarget, PlayerBotEscape, EnemyMoveMod, EnemyTactics, PlayerBotAbility, PlayerBotWeapon, UtilityCatalog, EditorPalette, Languages,
		LayoutWidgets, UiScreenLayout, UiHud, UiEditor, UiSplash, Galleries, TankStates,
		EditorDev, TankCorpse, MusicRules, UpgradeTree, BuffLooks, DepthLook, LightEditor, EffectEditor
	};
}

namespace menus
{
	inline constexpr std::string_view MainMenu = "main_menu";
	inline constexpr std::string_view Pause = "pause";
	inline constexpr std::string_view Settings = "settings";
	inline constexpr std::string_view Debug = "debug";
	inline constexpr std::string_view ProfileEditor = "profile_editor";
	inline constexpr std::string_view ConfirmNewGame = "confirm_new_game";
	inline constexpr std::string_view ConfirmRestart = "confirm_restart";
	inline constexpr std::string_view ConfirmLeave = "confirm_leave";
	inline constexpr std::string_view ConfirmRemove = "confirm_remove";
	inline constexpr std::string_view ConfirmJoin = "confirm_join";
	inline constexpr std::string_view JoinWait = "join_wait";
	inline constexpr std::string_view Custom = "custom";
}

namespace widgets
{
	inline constexpr std::string_view Button = "button";
	inline constexpr std::string_view Keycap = "keycap";
	inline constexpr std::string_view KeycapText = "keycap_text";
	inline constexpr std::string_view Icon = "icon";
	inline constexpr std::string_view SwitchBar = "switch_bar";
	inline constexpr std::string_view Overlay = "overlay";
	inline constexpr std::string_view ProfileWindow = "profile_window";
	inline constexpr std::string_view SeatHatch = "seat_hatch";
	inline constexpr std::string_view ControlHints = "control_hints";
	inline constexpr std::string_view HoldRing = "hold_ring";
	inline constexpr std::string_view SettingsPanel = "settings_panel";
	inline constexpr std::string_view SettingsDescription = "settings_desc";
	inline constexpr std::string_view TileMergeDebug = "tile_merge_debug";
	inline constexpr std::string_view LightDebug = "light_debug";
	inline constexpr std::string_view LightClasses = "light_classes";
	inline constexpr std::string_view LightSpawner = "light_spawner";
	inline constexpr std::string_view MainMenu = "main_menu";
	inline constexpr std::string_view HudHealthBar = "hud_health_bar";
	inline constexpr std::string_view HudAmmoBar = "hud_ammo_bar";
	inline constexpr std::string_view HudReloadBar = "hud_reload_bar";
	inline constexpr std::string_view HudEnemiesBar = "hud_enemies_bar";
	inline constexpr std::string_view UpgradeNode = "upgrade_node";
	inline constexpr std::string_view UpgradeBoxTitle = "upgrade_box_title";
	inline constexpr std::string_view UpgradeName = "upgrade_name";
	inline constexpr std::string_view UpgradeBlueprint = "upgrade_blueprint";
	inline constexpr std::string_view UpgradePanel = "upgrade_panel";
	inline constexpr std::string_view Tab = "tab";
	inline constexpr std::string_view Dock = "dock";
	inline constexpr std::string_view ListItem = "list_item";
	inline constexpr std::string_view MenuItem = "menu_item";
	inline constexpr std::string_view MenuSeparator = "menu_separator";
	inline constexpr std::string_view Backdrop = "backdrop";
	inline constexpr std::string_view HintsBar = "hints_bar";
	inline constexpr std::string_view Credits = "credits";
	inline constexpr std::string_view Loading = "loading";
	inline constexpr std::string_view ContextMenu = "context_menu";
	inline constexpr std::string_view Tile = "tile";
	inline constexpr std::string_view TileGrid = "tile_grid";
	inline constexpr std::string_view EditorPalette = "editor_palette";
	inline constexpr std::string_view EditorHistory = "editor_history";
	inline constexpr std::string_view EditorScript = "editor_script";
	inline constexpr std::string_view EditorLibrary = "editor_library";
	inline constexpr std::string_view EditorLevel = "editor_level";
}

namespace config_groups
{
	inline constexpr std::string_view Enemies = "cfg.enemy.";
	inline constexpr std::string_view Levels = "cfg.level.";
	inline constexpr std::string_view Weapons = "cfg.weapon.";
	inline constexpr std::string_view Widgets = "cfg.widget.";
	inline constexpr std::string_view Animations = "cfg.anim.";
	inline constexpr std::string_view Views = "cfg.view.";
	inline constexpr std::string_view Menus = "cfg.menu.";
}
} // namespace game::ids
