#include "platform/cocos/CocosStorage.h"

#include <filesystem>
#include <system_error>

#include "cocos2d.h"

namespace game::view::cocos
{

std::string CocosStorage::PathOf(const std::string& InName)
{
	return cocos2d::FileUtils::getInstance()->getWritablePath() + InName;
}

bool CocosStorage::Exists(const std::string& InName) const
{
	return cocos2d::FileUtils::getInstance()->isFileExist(PathOf(InName));
}

std::optional<std::string> CocosStorage::ReadText(const std::string& InName) const
{
	if (!Exists(InName))
	{
		return std::nullopt;
	}
	return cocos2d::FileUtils::getInstance()->getStringFromFile(PathOf(InName));
}

bool CocosStorage::WriteText(const std::string& InName, const std::string& InText)
{
	// Written beside and then renamed over, so a run cut short never leaves half a file.
	const std::string Path{ PathOf(InName) };
	const std::string Partial{ Path + ".partial" };
	if (!cocos2d::FileUtils::getInstance()->writeStringToFile(InText, Partial))
	{
		return false;
	}
	std::error_code Error;
	std::filesystem::rename(std::filesystem::path{ std::u8string{ Partial.begin(), Partial.end() } }, std::filesystem::path{ std::u8string{ Path.begin(), Path.end() } }, Error);
	return !Error;
}

} // namespace game::view::cocos
