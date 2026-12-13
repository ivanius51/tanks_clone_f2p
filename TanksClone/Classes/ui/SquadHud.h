#pragma once

#include <string>

#include "cocos2d.h"


#include "templates/TContainers.h"

namespace game
{
class Vehicle;
}

namespace game::view::cocos
{

/**
 * What the player sees of the other tanks of the team (the AI ally, later the second to fourth players), without a panel that covers the battlefield.
 * Three parts, all drawn in screen space over the world and absent in a single-player level:
 * - mode 0: a small health and ammo bar under each ally's tank, with its slot tag;
 * - mode 1: a chip per ally down the left edge (tag, health, ammo);
 * - arrows on the screen edge towards every ally who is out of view, with the distance in tiles (any mode but a level without allies).
 * The mode is the profile's squad display setting (bars, chips, off; off keeps the arrows). Sizes and the colour of each slot are in `squad` of the HUD config.
 */
class SquadHud : public cocos2d::Node
{
public:
	/** InWorld is the node the battlefield is drawn in: its transform places the bars under the tanks. */
	static SquadHud* create(cocos2d::Node* InWorld);

	void update(float InDelta) override;

private:
	/** How the squad is drawn, from the `squad` section of the HUD config. */
	struct Look
	{
		int Max{ 3 };
		cocos2d::Color4F SlotColors[3] = { { 0.88f, 0.27f, 0.24f, 1.0f }, { 0.29f, 0.64f, 0.90f, 1.0f }, { 0.95f, 0.70f, 0.20f, 1.0f } };
		float BarWidth{ 52.0f };
		float BarHealthHeight{ 7.0f };
		float BarAmmoHeight{ 3.0f };
		float UnderOffsetTiles{ 0.8f };
		float TagFontSize{ 13.0f };
		float ChipWidth{ 150.0f };
		float ChipHeight{ 40.0f };
		float ChipGap{ 8.0f };
		float ChipX{ 16.0f };
		float ChipTop{ 72.0f };
		float ChipFontSize{ 14.0f };
		float ArrowSize{ 16.0f };
		float ArrowMargin{ 28.0f };
		float ArrowFontSize{ 14.0f };
	};

	/** A label whose text is set only when it changes. */
	struct Text
	{
		cocos2d::Label* Node{ nullptr };
		std::string Shown;
	};

	bool init(cocos2d::Node* InWorld);
	void LoadLook();
	void ShowText(Text& InOutText, const std::string& InValue, const cocos2d::Vec2& InPosition, const cocos2d::Color3B& InColor, const cocos2d::Vec2& InAnchor);
	void DrawBars(const Vehicle& InAlly, int InSlot, const cocos2d::Vec2& InScreen);
	void DrawChip(const Vehicle& InAlly, int InSlot, const cocos2d::Rect& InVisible);
	void DrawArrow(const Vehicle& InAlly, int InSlot, const cocos2d::Vec2& InScreen, const cocos2d::Rect& InVisible);
	cocos2d::Color4F AllyColor(const Vehicle& InAlly, int InSlot) const;
	cocos2d::Color3B AllyColor3B(const Vehicle& InAlly, int InSlot) const;
	cocos2d::Vec2 ScreenPosition(const Vehicle& InTank) const;

	cocos2d::Node* World{ nullptr };
	cocos2d::DrawNode* Canvas{ nullptr };
	Look Settings;
	TArray<Text> Tags;
	TArray<Text> ArrowTexts;
};
} // namespace game::view::cocos
