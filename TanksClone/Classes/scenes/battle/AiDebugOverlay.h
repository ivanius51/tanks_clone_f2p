#pragma once

#include <string>

#include "cocos2d.h"

#include "templates/TContainers.h"

namespace game
{
class PlayerBot;
class Vehicle;
} // namespace game

namespace game::view::cocos
{
/** What the physics collides with and what the enemies and the bot are thinking, drawn over the map (a debug tool). */
class AiDebugOverlay
{
public:
	void Attach(cocos2d::Node& InHost, cocos2d::Node& InWorld);
	void Toggle() { bShown = !bShown; }
	void Show() { bShown = true; }
	void Hide() { bShown = false; }
	void Update(PlayerBot* InBot, const Vehicle* InPlayer);

private:
	/** What movement and bullets collide with; needs no bot. */
	void DrawPhysics(const Vehicle* InPlayer);
	void DrawBotDebug(PlayerBot* InBot, const Vehicle* InPlayer, std::string& InOutPanel);

	bool bShown{ false };
	cocos2d::Node* AiDebugLayer{ nullptr };
	cocos2d::DrawNode* AiDebugDraw{ nullptr };
	TArray<cocos2d::Label*> AiDebugLabels;
	cocos2d::Label* AiDebugPanel{ nullptr };
	cocos2d::Label* AiBotPanel{ nullptr };
	cocos2d::DrawNode* AiPanelBackground{ nullptr };
};
} // namespace game::view::cocos
