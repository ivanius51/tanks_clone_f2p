#include "model/render/RenderLayer.h"

namespace game::model
{
namespace
{
constexpr std::array<std::string_view, RenderLayerCount> Keys = { "floor", "ground", "ground_shadow", "walls", "grade", "debris", "pickups", "tanks", "bullets", "high_bullets", "canopy", "wall_shadows", "effects", "effects_top" };
constexpr std::array<int, RenderLayerCount> FallbackOrders = { 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52 };
}

std::string_view GetRenderLayerKey(const RenderLayer InLayer)
{
	return Keys[static_cast<size_t>(InLayer)];
}

bool FindRenderLayer(const std::string_view InKey, RenderLayer& OutLayer)
{
	for (size_t Index = 0; Index < Keys.size(); ++Index)
	{
		if (Keys[Index] == InKey)
		{
			OutLayer = static_cast<RenderLayer>(Index);
			return true;
		}
	}
	return false;
}

RenderLayers::RenderLayers()
	: Orders{ FallbackOrders }
{
}

void RenderLayers::Load(const IConfigNode& InNode)
{
	for (size_t Index = 0; Index < Orders.size(); ++Index)
	{
		Orders[Index] = InNode.GetValueOr(Keys[Index], Orders[Index]);
	}
}

int RenderLayers::GetOrder(const RenderLayer InLayer) const
{
	return Orders[static_cast<size_t>(InLayer)];
}
} // namespace game::model
