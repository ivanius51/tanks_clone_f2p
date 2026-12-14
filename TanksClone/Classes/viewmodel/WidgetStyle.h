#pragma once

#include <string>
#include <string_view>

#include "model/render/Gradient.h"
#include "model/render/TextSize.h"
#include "model/base/MathTypes.h"
#include "model/input/ActionTrigger.h"
#include "model/ui/PressBehavior.h"
#include "templates/TContainers.h"

namespace game::model
{
class IConfigNode;
}

namespace game::viewmodel
{
/** The shared colors of every screen (configs/ui/widgets.json, "colors"). */
struct WidgetColors
{
	model::Color TextNormal{ 235, 235, 235 };
	model::Color TextDim{ 150, 150, 160 };
	model::Color Accent{ 255, 205, 70 };
	model::Color Good{ 110, 220, 110 };
	model::Color Bad{ 235, 90, 80 };
	model::Color Panel{ 20, 23, 31, 245 };
	model::Color PanelBorder{ 115, 128, 153 };
	model::Color ButtonColor{ 41, 48, 66 };
	model::Color ButtonPressed{ 26, 31, 43 };
	model::Color ButtonDisabled{ 28, 31, 38 };
	model::Color ButtonBorder{ 89, 102, 128 };
	model::Color Selection{ 255, 204, 64 };
	model::Color ScreenBackground{ 14, 17, 24 };
	model::Color GridLine{ 255, 255, 255, 10 };
	model::Color Dim{ 0, 0, 0, 170 };
	model::Color Outline{ 0, 0, 0 };

	const model::Color* Find(std::string_view InName) const;
};

/** How a button is drawn (configs/ui/widgets.json, "button_styles"): fills may be a flat color or a gradient. */
struct ButtonStyle
{
	model::Gradient Fill;
	model::Gradient Pressed;
	model::Gradient Disabled;
	model::Color Border{ 89, 102, 128 };
	model::Color Text{ 235, 235, 235 };
	float Radius{ 0.0f };
};

/**
 * The look shared by all widgets (configs/ui/widgets.json): colors, text-size factors, buttons, overlays, toasts.
 * The initial values are the fallbacks for missing keys.
 */
struct WidgetStyle
{
	WidgetColors Colors;
	model::TextScales TextScales;
	std::string SystemFont{ "Arial" };
	float DecorativeFontScale{ 0.55f };
	int LabelOutline{ 2 };

	float BorderWidth{ 2.0f };
	float ButtonHeight{ 52.0f };

	float ToastFontSize{ 26.0f };
	float ToastShowTime{ 2.0f };
	float ToastFadeTime{ 0.4f };

	float SceneFadeTime{ 0.25f };

	float HintsMargin{ 12.0f };

	model::RepeatRules Repeat;
	model::TriggerRules Trigger;
	/** Slower than a held arrow button: menus are short and wrap around. */
	model::RepeatRules NavRepeat{ 0.35f, 0.12f };

	ButtonStyle DefaultButton;
	TArray<std::pair<std::string, ButtonStyle>> ButtonStyles;

	// The style of that id; the default one when there is none (or the id is empty).
	const ButtonStyle& FindButtonStyle(std::string_view InId) const;
	TArray<std::string> GetButtonStyleIds() const;

	static WidgetStyle FromConfig(const model::IConfigNode* InNode, TArray<std::string>& OutMissing);
};
} // namespace game::viewmodel
