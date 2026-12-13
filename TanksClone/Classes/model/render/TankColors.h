#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "model/base/ConfigNode.h"
#include "model/base/MathTypes.h"
#include "templates/TContainers.h"

namespace game::model
{
/** The colours of one player slot: the turret carries the player colour, the hull a real-world tank colour. An unset part keeps the art as drawn. */
struct TankSlotColors
{
	bool bTurret{ false };
	bool bHull{ false };
	Color Turret;
	Color Hull;
};

/** A tank's own colours; a part it leaves unset takes the slot's. */
inline TankSlotColors WithFallback(const TankSlotColors& InOwn, const TankSlotColors& InSlot)
{
	TankSlotColors Result{ InSlot };
	if (InOwn.bHull)
	{
		Result.bHull = true;
		Result.Hull = InOwn.Hull;
	}
	if (InOwn.bTurret)
	{
		Result.bTurret = true;
		Result.Turret = InOwn.Turret;
	}
	return Result;
}

/** The colours per player slot ("slots" in configs/looks/tank_look.json): [{"turret": [r, g, b], "hull": [r, g, b]}, ...], slot 0 is the first player. */
class TankColorSettings
{
public:
	static TankColorSettings FromNode(const IConfigNode& InSlots)
	{
		TankColorSettings Result;
		for (std::size_t Index = 0; Index < InSlots.GetItemCount(); ++Index)
		{
			const IConfigNode* const Item = InSlots.GetItem(Index);
			Result.Slots.PushBack(Item ? ReadSlot(*Item) : TankSlotColors{});
		}
		return Result;
	}

	/** Slots past the configured ones repeat from the first; no slots at all leaves the art alone. */
	const TankSlotColors& GetSlot(const int InSlot) const
	{
		static const TankSlotColors Plain;
		if (Slots.IsEmpty() || InSlot < 0)
		{
			return Plain;
		}
		return Slots[static_cast<std::size_t>(InSlot) % Slots.Size()];
	}

	int GetSlotCount() const { return static_cast<int>(Slots.Size()); }

private:
	static bool ReadColor(const IConfigNode& InParent, const std::string_view InKey, Color& OutColor)
	{
		const IConfigNode* const Node = InParent.FindChild(InKey);
		if (!Node || Node->GetItemCount() < 3)
		{
			return false;
		}
		const auto Channel = [Node](const std::size_t InIndex)
		{
			const IConfigNode* const Item = Node->GetItem(InIndex);
			const std::optional<double> Value{ Item ? Item->ReadNumber() : std::nullopt };
			return static_cast<std::uint8_t>(Value ? std::clamp(*Value, 0.0, 255.0) : 0.0);
		};
		OutColor = Color(Channel(0), Channel(1), Channel(2));
		return true;
	}

	static TankSlotColors ReadSlot(const IConfigNode& InItem)
	{
		TankSlotColors Result;
		Result.bTurret = ReadColor(InItem, "turret", Result.Turret);
		Result.bHull = ReadColor(InItem, "hull", Result.Hull);
		return Result;
	}

	TArray<TankSlotColors> Slots;
};

/** The colours a profile may pick for one tank part ("turret_colors", "hull_colors"). Choice 0 is the art as the slot draws it. */
class TankColorPresets
{
public:
	static TankColorPresets FromNode(const IConfigNode& InColors)
	{
		TankColorPresets Result;
		for (std::size_t Index = 0; Index < InColors.GetItemCount(); ++Index)
		{
			const IConfigNode* const Item = InColors.GetItem(Index);
			if (!Item || Item->GetItemCount() < 3)
			{
				continue;
			}
			const auto Channel = [Item](const std::size_t InChannel)
			{
				const IConfigNode* const Value = Item->GetItem(InChannel);
				const std::optional<double> Read{ Value ? Value->ReadNumber() : std::nullopt };
				return static_cast<std::uint8_t>(Read ? std::clamp(*Read, 0.0, 255.0) : 0.0);
			};
			Result.Colors.PushBack(Color(Channel(0), Channel(1), Channel(2)));
		}
		return Result;
	}

	/** The presets and the original. */
	int GetChoiceCount() const { return static_cast<int>(Colors.Size()) + 1; }

	/** 0 also for a colour that is no preset. */
	int Find(const bool bInSet, const Color& InColor) const
	{
		for (int Index = 0; bInSet && Index < static_cast<int>(Colors.Size()); ++Index)
		{
			const Color& Preset{ Colors[static_cast<std::size_t>(Index)] };
			if (Preset.R == InColor.R && Preset.G == InColor.G && Preset.B == InColor.B)
			{
				return Index + 1;
			}
		}
		return 0;
	}

	/** Sets the part to the choice InStep away, wrapping. */
	void Step(bool& bInOutSet, Color& InOutColor, const int InStep) const
	{
		const int Count{ GetChoiceCount() };
		const int Next{ ((Find(bInOutSet, InOutColor) + InStep) % Count + Count) % Count };
		bInOutSet = Next > 0;
		InOutColor = Next > 0 ? Colors[static_cast<std::size_t>(Next - 1)] : Color();
	}

private:
	TArray<Color> Colors;
};
} // namespace game::model
