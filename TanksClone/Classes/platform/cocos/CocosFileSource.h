#pragma once

#include "ports/IFileSource.h"

namespace game::view::cocos
{
/** IFileSource over the engine's resource root and search paths; a file in an earlier one wins. */
class CocosFileSource final : public ports::IFileSource
{
public:
	bool Exists(const std::string& InPath) const override;
	std::optional<std::string> Read(const std::string& InPath) const override;
	std::string Locate(const std::string& InPath) const override;
	TArray<std::string> List(const std::string& InFolder) const override;
};
} // namespace game::view::cocos
