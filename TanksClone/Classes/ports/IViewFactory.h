#pragma once

#include "core/ObjectEnums.h"
#include "game/objects/GameObjectFwd.h"
#include "model/base/JsonValue.h"

namespace game::model
{
struct Vec2f;
}

namespace game::ports
{
/**
 * Where views are made, as the renderer knows it (the Cocos view factory takes its parent node). The game only passes it
 * on. It converts from any pointer so that callers hand over their node as it is.
 */
struct FViewLayer
{
	FViewLayer() = default;
	FViewLayer(void* const InNative)
		: Native(InNative)
	{
	}

	void* Native{ nullptr };
};

/** Gives game objects their views and takes them back. */
class IViewFactory
{
public:
	virtual ~IViewFactory() = default;

	/** Builds the view InData describes in InLayer and hands InObject its visual; false when there is none to build. */
	virtual bool Attach(GameObjectState& InObject, EObjectType InType, const model::JsonValue::Object& InData, FViewLayer InLayer) = 0;
	/** The object is gone; bInReusable keeps its view for the next object of the kind. */
	virtual void Release(const GameObjectState& InObject, bool bInReusable) = 0;
	/** The layer the object's view lies in; empty once the view is gone. */
	virtual FViewLayer FindLayerOf(const GameObjectState& InObject) const = 0;
	/** The marker that flashes where an enemy is about to appear. */
	virtual void PlaySpawnFlash(FViewLayer InLayer, const model::Vec2f& InPosition) = 0;
	/** Drops the views kept for reuse. */
	virtual void ClearPool() = 0;
};
} // namespace game::ports
