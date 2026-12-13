#pragma once

#include <string>

#include "services/ProfileManager.h"

namespace game::model
{
class IConfigNode;
}

namespace game
{
/** Converts the player profile to and from JSON text; knows nothing about where the text is kept. */
class ProfileSerializer
{
public:
	static std::string ToJson(const PlayerProfile& InProfile);
	static PlayerProfile FromJson(const model::IConfigNode& InNode, DeviceSettings* OutSettings = nullptr, int InLevelCount = 0);
	static std::string SettingsToJson(const DeviceSettings& InSettings);
	static DeviceSettings SettingsFromJson(const model::IConfigNode& InNode);
};
} // namespace game
