#pragma once

#include <string_view>

#include "model/input/InputTypes.h"
#include "model/input/InputBindings.h"
#include "ui/LayoutWidget.h"

namespace game::view::cocos
{
/** Creates the widgets described by the widget files (configs/ui/widgets/<name>.json, registered as cfg.widget.<name>). */
class WidgetFactory
{
public:
	static LayoutWidget* Create(std::string_view InId);

	/** The universal button prompt: a picture when the frame exists, else the key name in a text cap. */
	static LayoutWidget* CreateKeycap(const std::string& InKeyName, const std::string& InFrame = std::string());
	/** Shows a picture (frame) or the text cap (name) in a keycap widget. */
	static void SetKeycap(LayoutWidget* InKeycap, const std::string& InKeyName, const std::string& InFrame);
	/** SetKeycap with the name and picture of an action's button. */
	static void SetKeycap(LayoutWidget* InKeycap, model::InputContext InContext, model::InputAction InAction);
	static LayoutWidget* CreateIcon(const std::string& InFrame);
};
} // namespace game::view::cocos
