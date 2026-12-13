#pragma once

#include <string>

#include "model/input/PromptIcons.h"
#include "cocos2d.h"

#include "model/input/InputTypes.h"
#include "templates/TContainers.h"

namespace game::model
{
class ScreenLayout;
struct GameSession;
struct TankSlotColors;
}

namespace game
{
class Ability;
class Vehicle;
}

namespace game::view::cocos
{
namespace widgets
{
	class Button;
}

class LayoutWidget;

/**
 * The game's HUD, laid out like a MOBA:
 * - a thin bar at the top with the level: name, wave, enemies left, score and coins;
 * - the player's panel at the bottom: portrait, health and ammo bars, stats, ability
 * slots (hotkey, icon, cooldown) and the active buffs, each with a progress bar under it.
 * The bars float: they stretch over the whole window width and stick to its top and bottom edges; the level
 * texts and the player's panel to the left corners, the score to the right, the ability slots to the middle.
 * Put it at the origin of the design area.
 */
class Hud : public cocos2d::Node
{
public:
	static Hud* create(const model::GameSession* InSession);

	void update(float InDelta) override;

private:
	/** One ability slot of the panel. */
	struct Slot
	{
		cocos2d::Node* Root{ nullptr };
		cocos2d::Node* Icon{ nullptr };
		std::string ShownIcon;
		cocos2d::DrawNode* Cooldown{ nullptr };
		cocos2d::Label* Timer{ nullptr };
		int ShownCooldown{ -1 };
		int ShownSeconds{ -1 };
	};

	/**
	 * One player's panel: portrait, health, ammo and reload bars, stats and ability slots with that player's prompts.
	 * Player 2's is the mirror of player 1's (docs/UX_HUD_COOP.md): same sizes, hung on the right edge.
	 */
	struct PlayerPanel
	{
		std::size_t Index{ 0 };
		cocos2d::Node* Root{ nullptr };
		cocos2d::Node* Portrait{ nullptr };
		cocos2d::Sprite* PortraitTrackLeft{ nullptr };
		cocos2d::Sprite* PortraitTrackRight{ nullptr };
		cocos2d::Sprite* PortraitHull{ nullptr };
		cocos2d::Sprite* PortraitTurret{ nullptr };
		cocos2d::Label* Tag{ nullptr };
		cocos2d::Node* Edge{ nullptr };
		cocos2d::Node* Shade{ nullptr };
		LayoutWidget* Health{ nullptr };
		LayoutWidget* Ammo{ nullptr };
		LayoutWidget* Reload{ nullptr };
		cocos2d::Label* Stats{ nullptr };
		cocos2d::Node* SlotsRoot{ nullptr };
		TArray<Slot> Slots;
		bool bSlotsBuilt{ false };
		bool bSlotsBeside{ false };
		model::InputDevice ShownDevice{ model::InputDevice::Keyboard };
		model::PadFamily ShownFamily{ model::PadFamily::Xbox };
		std::string ShownHealth;
		std::string ShownAmmo;
		std::string ShownStats;
		int ShownHealthPercent{ -1 };
		int ShownAmmoPercent{ -1 };
		int ShownReloadPercent{ -1 };
	};

	bool init(const model::GameSession* InSession);
	void BuildTopBar();
	void BuildPlayerPanel();
	void BuildPanel(PlayerPanel& OutPanel, std::size_t InIndex);
	void BuildSlots(PlayerPanel& InPanel, Vehicle& InPlayer);
	widgets::Button* CreateSwitchButton(std::size_t InPlayer, const std::string& InKeyText, const std::string& InKeyIcon);
	void Relayout(const model::ScreenLayout& InLayout);
	void DrawBand(cocos2d::DrawNode* InNode, float InWidth, float InHeight);
	void UpdatePortrait(PlayerPanel& InPanel, const model::TankSlotColors& InColors);

	void UpdateTopBar();
	void UpdatePanel(PlayerPanel& InPanel, Vehicle* InPlayer);
	void UpdateSlots(PlayerPanel& InPanel, Vehicle* InPlayer, bool bInTwoPlayers);
	/** Where the panel's x sits: player 2's runs from the right. */
	float PanelX(const PlayerPanel& InPanel, float InX) const;

	cocos2d::Label* AddLabel(cocos2d::Node* InParent, const cocos2d::Vec2& InPosition, float InFontSize,
		const cocos2d::Vec2& InAnchor = cocos2d::Vec2(0.0f, 0.5f));
	cocos2d::Sprite* CreateIcon(const std::string& InFrame, const cocos2d::Color3B& InColor, float InSize);
	cocos2d::Node* CreateAbilityIcon(const Ability& InAbility, float InSize);

	const model::GameSession* Session{ nullptr };

	cocos2d::Node* Top{ nullptr };
	cocos2d::DrawNode* TopBackground{ nullptr };
	cocos2d::Label* LevelLabel{ nullptr };
	cocos2d::Label* WaveLabel{ nullptr };
	cocos2d::Label* EnemiesLabel{ nullptr };
	LayoutWidget* EnemiesBar{ nullptr };
	cocos2d::Label* ScoreLabel{ nullptr };

	cocos2d::Node* Panel{ nullptr };
	cocos2d::DrawNode* PanelBackground{ nullptr };
	PlayerPanel Panels[2];
	cocos2d::Node* JoinHint{ nullptr };
	std::string ShownEnemies;
	std::string ShownScore;
	std::string ShownWave;
	int ShownEnemiesPercent{ -1 };
};
} // namespace game::view::cocos
