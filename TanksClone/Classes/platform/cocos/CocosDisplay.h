#pragma once

#include "ports/IDisplay.h"

namespace game::view::cocos
{
/** IDisplay over the engine's window, through platform/DisplaySettings. */
class CocosDisplay final : public ports::IDisplay
{
public:
	void SetVerticalSync(bool bInEnabled) override;
	void ApplyTextureQuality(int InSetting) override;
	void ApplyWindowMode(EWindowMode InMode, const std::optional<PixelPoint>& InPosition) override;
	void WatchWindowMoves(const TFunction<void(PixelPoint), UiCallbackInlineSize>& InOnMoved) override;
};
} // namespace game::view::cocos
