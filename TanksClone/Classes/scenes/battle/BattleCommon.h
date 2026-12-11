#pragma once

#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

#include "cocos2d.h"

#include "core/GameContext.h"
#include "model/base/JsonValue.h"
#include "services/DifficultyManager.h"
#include "services/ResourceManager.h"
#include "services/StringsManager.h"

namespace game::model
{
class ResourceId;
}

namespace game::view::cocos
{
/** What the parts of the game scene share. */
inline constexpr int ZHud = 50;
inline constexpr int ZOverlay = 100;
inline constexpr float DebugPanelX = 0.01f;
inline constexpr float DebugPanelY = 0.8f;

inline std::string Text(const std::string& InId)
{
	return GameContext::Get<StringsManager>().GetString(InId);
}

inline const model::DifficultyDef& CurrentDifficulty()
{
	return GameContext::Get<DifficultyManager>().GetCurrent();
}

inline std::string_view ConfigPath(const model::ResourceId& InConfig)
{
	return GameContext::Get<ResourceManager>().ResolvePath(InConfig, model::ResourceKind::Config).View();
}

inline model::JsonValue::Object PositionOverride(const cocos2d::Vec2& InPosition)
{
	model::JsonValue::Object Overrides;
	Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ InPosition.x, InPosition.y }));
	return Overrides;
}

inline int ScaleCoins(const int InCoins)
{
	return static_cast<int>(std::lround(InCoins * CurrentDifficulty().Coins));
}

inline std::string FormatTuneValue(const float InValue)
{
	char Buffer[16];
	std::snprintf(Buffer, sizeof(Buffer), "%.2f", InValue);
	return Buffer;
}
} // namespace game::view::cocos
