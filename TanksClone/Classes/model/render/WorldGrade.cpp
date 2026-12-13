#include "model/render/WorldGrade.h"

#include <string>
#include "model/base/ConfigNode.h"

namespace game::model
{
namespace
{
	constexpr int MaxChannel{ 255 };

	std::uint8_t ScaleChannel(const std::uint8_t InBase, const std::uint8_t InGrade)
	{
		return static_cast<std::uint8_t>(static_cast<int>(InBase) * InGrade / MaxChannel);
	}
}

void WorldGrade::Load(const IConfigNode& InNode)
{
	InNode.TryRead("default", DefaultColor);
	const IConfigNode* const TilesetList = InNode.FindChild("tilesets");
	if (!TilesetList)
	{
		return;
	}
	for (const std::string& Key : TilesetList->GetKeys())
	{
		Color Value{ DefaultColor };
		if (TilesetList->TryRead(Key, Value))
		{
			Tilesets[Key] = Value;
		}
	}
}

Color WorldGrade::GetColor(const std::string_view InTileset) const
{
	const Color* const Found = Tilesets.Find(InTileset);
	return Found ? *Found : DefaultColor;
}

Color WorldGrade::Multiply(const Color& InBase, const Color& InGrade)
{
	return { ScaleChannel(InBase.R, InGrade.R), ScaleChannel(InBase.G, InGrade.G), ScaleChannel(InBase.B, InGrade.B) };
}

bool WorldGrade::IsNeutral(const Color& InColor)
{
	return InColor.R == MaxChannel && InColor.G == MaxChannel && InColor.B == MaxChannel;
}
} // namespace game::model
