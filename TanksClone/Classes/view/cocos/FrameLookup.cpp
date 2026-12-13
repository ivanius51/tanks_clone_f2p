#include "view/cocos/FrameLookup.h"

#include <array>
#include <new>

#include "cocos2d.h"

#include "core/GameContext.h"
#include "services/ResourceManager.h"

namespace game::view::cocos
{
namespace
{
	constexpr int PlaceholderSide{ 16 };
	constexpr int PlaceholderCell{ 4 };
	// A name no atlas uses; the frame cache owns the placeholder under it, so it goes with the cache.
	constexpr const char* PlaceholderName = "__missing_frame__";

	// Magenta and black checker: impossible to mistake for real art.
	cocos2d::SpriteFrame* CreatePlaceholderFrame()
	{
		std::array<unsigned char, PlaceholderSide * PlaceholderSide * 4> Pixels{};
		for (int Y = 0; Y < PlaceholderSide; ++Y)
		{
			for (int X = 0; X < PlaceholderSide; ++X)
			{
				const bool bMagenta{ ((X / PlaceholderCell) + (Y / PlaceholderCell)) % 2 == 0 };
				unsigned char* const Pixel = &Pixels[(Y * PlaceholderSide + X) * 4];
				Pixel[0] = bMagenta ? 255 : 0;
				Pixel[1] = 0;
				Pixel[2] = bMagenta ? 255 : 0;
				Pixel[3] = 255;
			}
		}
		cocos2d::Texture2D* const Texture = new (std::nothrow) cocos2d::Texture2D();
		if (!Texture)
		{
			return nullptr;
		}
		const cocos2d::Size Side(static_cast<float>(PlaceholderSide), static_cast<float>(PlaceholderSide));
		Texture->initWithData(Pixels.data(), static_cast<ssize_t>(Pixels.size()), cocos2d::Texture2D::PixelFormat::RGBA8888, PlaceholderSide, PlaceholderSide, Side);
		Texture->setAliasTexParameters();
		cocos2d::SpriteFrame* const Frame = cocos2d::SpriteFrame::createWithTexture(Texture, cocos2d::Rect(cocos2d::Vec2::ZERO, Side));
		Texture->release();
		return Frame;
	}

	cocos2d::SpriteFrame* GetPlaceholderFrame()
	{
		cocos2d::SpriteFrameCache* const Cache = cocos2d::SpriteFrameCache::getInstance();
		if (cocos2d::SpriteFrame* const Existing = Cache->getSpriteFrameByName(PlaceholderName))
		{
			return Existing;
		}
		if (cocos2d::SpriteFrame* const Created = CreatePlaceholderFrame())
		{
			Cache->addSpriteFrame(Created, PlaceholderName);
			return Created;
		}
		return nullptr;
	}
}

cocos2d::SpriteFrame* FindFrame(const std::string& InName)
{
	ResourceManager& Resources{ GameContext::Get<ResourceManager>() };
	if (cocos2d::SpriteFrame* const Frame = cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(InName))
	{
		Resources.ReportOk(ResourceManager::FrameKind, InName);
		return Frame;
	}
	Resources.ReportMissing(ResourceManager::FrameKind, InName, "no atlas holds it");
	return GetPlaceholderFrame();
}

bool IsPlaceholder(const cocos2d::SpriteFrame* const InFrame)
{
	return InFrame && InFrame == cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(PlaceholderName);
}
} // namespace game::view::cocos
