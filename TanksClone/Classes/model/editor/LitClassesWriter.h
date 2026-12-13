#pragma once

#include <array>
#include <cstdio>
#include <string>
#include <string_view>

#include "model/editor/LightFeatureTable.h"

namespace game::model
{
/** Writes the "lit_classes" block of depth_look.json from the class profiles and puts it back into the file text without touching the rest. */
class LitClassesWriter
{
public:
	static std::string Format(const std::array<LightFeatures, LitClassCount>& InClasses)
	{
		std::string Text{ "\"lit_classes\": {\n" };
		for (int ClassIndex = 0; ClassIndex < LitClassCount; ++ClassIndex)
		{
			const LightFeatures& Features{ InClasses[static_cast<std::size_t>(ClassIndex)] };
			Text += "\t\t\"" + std::string(GetLitClassCaption(static_cast<LitClass>(ClassIndex))) + "\": { ";
			Text += "\"highlight\": " + Bool(Features.bHighlight) + ", \"dark_edge\": " + Bool(Features.bDarkEdge) + ", \"bump\": " + Bool(Features.bBump);
			Text += ", \"normal_map\": " + Bool(Features.bNormalMap) + ", \"flashes\": " + Bool(Features.bFlashes) + ", \"tile_normals\": " + Bool(Features.bTileNormals);
			AppendScale(Text, "highlight_scale", Features.HighlightScale);
			AppendScale(Text, "dark_edge_scale", Features.DarkEdgeScale);
			AppendScale(Text, "bump_scale", Features.BumpScale);
			Text += ClassIndex + 1 < LitClassCount ? " },\n" : " }\n";
		}
		Text += "\t}";
		return Text;
	}

	/** Replaces the block that starts at the "lit_classes" key; false when the file has no such block. */
	static bool Replace(std::string& InOutFile, const std::string& InBlock)
	{
		const std::size_t Start{ InOutFile.find("\"lit_classes\"") };
		if (Start == std::string::npos)
		{
			return false;
		}
		const std::size_t Open{ InOutFile.find('{', Start) };
		if (Open == std::string::npos)
		{
			return false;
		}
		int Depth{ 0 };
		for (std::size_t Index = Open; Index < InOutFile.size(); ++Index)
		{
			Depth += InOutFile[Index] == '{' ? 1 : InOutFile[Index] == '}' ? -1
																		   : 0;
			if (Depth == 0)
			{
				InOutFile.replace(Start, Index + 1 - Start, InBlock);
				return true;
			}
		}
		return false;
	}

private:
	static std::string Bool(const bool bInValue) { return bInValue ? "true" : "false"; }

	static void AppendScale(std::string& OutText, const char* const InKey, const float InScale)
	{
		if (InScale == 1.0f)
		{
			return;
		}
		char Buffer[32];
		std::snprintf(Buffer, sizeof(Buffer), "%.3g", static_cast<double>(InScale));
		OutText += std::string(", \"") + InKey + "\": " + Buffer;
	}
};
} // namespace game::model
