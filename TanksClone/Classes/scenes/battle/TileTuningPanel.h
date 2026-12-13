#pragma once

#include "cocos2d.h"

namespace game::view::cocos
{
class LayoutWidget;
class LevelScenery;

/** The debug sliders of the merge look (F5). */
class TileTuningPanel
{
public:
	void Toggle(cocos2d::Node& InHost, LevelScenery& InScenery);

private:
	LayoutWidget* Panel{ nullptr };
};
} // namespace game::view::cocos
