#include "platform/cocos/CocosFileSource.h"

#include <algorithm>
#include <vector>

#include "cocos2d.h"

namespace game::view::cocos
{
namespace
{
	std::string NormalizeSlashes(std::string InPath)
	{
		std::replace(InPath.begin(), InPath.end(), '\\', '/');
		return InPath;
	}
}

bool CocosFileSource::Exists(const std::string& InPath) const
{
	return cocos2d::FileUtils::getInstance()->isFileExist(InPath);
}

std::optional<std::string> CocosFileSource::Read(const std::string& InPath) const
{
	if (!Exists(InPath))
	{
		return std::nullopt;
	}
	const cocos2d::Data Bytes{ cocos2d::FileUtils::getInstance()->getDataFromFile(InPath) };
	if (Bytes.isNull())
	{
		return std::string();
	}
	return std::string(reinterpret_cast<const char*>(Bytes.getBytes()), static_cast<std::size_t>(Bytes.getSize()));
}

std::string CocosFileSource::Locate(const std::string& InPath) const
{
	return cocos2d::FileUtils::getInstance()->fullPathForFilename(InPath);
}

TArray<std::string> CocosFileSource::List(const std::string& InFolder) const
{
	auto* const Files = cocos2d::FileUtils::getInstance();
	// the folder may live under the default resources root or under any search path
	std::vector<std::string> Roots{ Files->getSearchPaths() };
	Roots.insert(Roots.begin(), Files->getDefaultResourceRootPath());

	TArray<std::string> Result;
	TSet<std::string> Seen;
	for (const std::string& CurrentRoot : Roots)
	{
		std::string RootDir{ NormalizeSlashes(CurrentRoot) };
		if (!RootDir.empty() && RootDir.back() != '/')
		{
			RootDir += '/';
		}
		const std::string Folder{ RootDir + InFolder };
		if (!Files->isDirectoryExist(Folder))
		{
			continue;
		}
		std::vector<std::string> Found;
		Files->listFilesRecursively(Folder, &Found);
		for (const std::string& File : Found)
		{
			const std::string Path{ NormalizeSlashes(File) };
			if (Path.empty() || Path.back() == '/' || Path.compare(0, Folder.size(), Folder) != 0)
			{
				continue;
			}
			const std::string Relative{ InFolder + Path.substr(Folder.size()) };
			if (!Seen.Contains(Relative))
			{
				Seen.Insert(Relative);
				Result.PushBack(Relative);
			}
		}
	}
	return Result;
}
} // namespace game::view::cocos
