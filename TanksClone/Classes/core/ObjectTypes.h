#pragma once

#include <memory>

#include "model/base/ConfigNode.h"
#include "model/base/JsonValue.h"
#include "model/base/RefCounted.h"

namespace game
{
/** A parsed JSON config file. */
struct ObjectConfig
{
	model::JsonValue Values;
	THandle<const model::IConfigNode> Node;
};
} // namespace game
