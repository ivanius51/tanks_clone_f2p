#include "platform/cocos/CocosDisplay.h"

#include "platform/DisplaySettings.h"

namespace game::view::cocos
{
void CocosDisplay::SetVerticalSync(const bool bInEnabled)
{
	SetVerticalSyncEnabled(bInEnabled);
}

void CocosDisplay::ApplyTextureQuality(const int InSetting)
{
	ApplyTextureQualitySetting(InSetting);
}

void CocosDisplay::ApplyWindowMode(const EWindowMode InMode, const std::optional<PixelPoint>& InPosition)
{
	game::ApplyWindowMode(InMode, InPosition);
}

void CocosDisplay::WatchWindowMoves(const TFunction<void(PixelPoint), UiCallbackInlineSize>& InOnMoved)
{
	game::WatchWindowMoves(InOnMoved);
}
} // namespace game::view::cocos
