#pragma once

#include <optional>

#include "model/render/DisplayTypes.h"
#include "templates/TFunction.h"

namespace game::ports
{
/**
 * Port: the window and the screen settings of the player's profile: vertical sync, the window mode and place,
 * and which texture set is in use. How they reach the screen (a window system, a browser page) is the adapter's business.
 */
class IDisplay
{
public:
	virtual ~IDisplay() = default;

	virtual void SetVerticalSync(bool bInEnabled) = 0;
	/** The texture set as a profile number; a number of a removed set means the biggest one. */
	virtual void ApplyTextureQuality(int InSetting) = 0;
	virtual void ApplyWindowMode(EWindowMode InMode, const std::optional<PixelPoint>& InPosition) = 0;
	/** Calls back when the player moves the window. */
	virtual void WatchWindowMoves(const TFunction<void(PixelPoint), UiCallbackInlineSize>& InOnMoved) = 0;
};
} // namespace game::ports
