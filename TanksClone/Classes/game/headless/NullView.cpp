#include "game/headless/NullView.h"

#include "viewmodel/GameObjectState.h"

namespace game::headless
{
NullObjectVisual::NullObjectVisual(const float InSize) : Size(InSize, InSize)
{
}

bool NullViewFactory::Attach(GameObjectState& InObject, const EObjectType, const model::JsonValue::Object& InData, const ports::FViewLayer InLayer)
{
	if (!InLayer.Native || !InData.Find("node_type"))
	{
		return false;
	}
	InObject.AdoptVisual(MakeUnique<NullObjectVisual>(TileSize));
	InObject.FitVisualToConfiguredSize(TileSize);
	return true;
}
} // namespace game::headless
