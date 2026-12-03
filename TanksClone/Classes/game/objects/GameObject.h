#pragma once

#include "game/objects/GameObjectFwd.h"
#include "math/CCGeometry.h"
#include "templates/TFunction.h"
#include "templates/TRefCountedHandle.h"
#include "viewmodel/GameObjectState.h"

namespace game
{
using FGameObjectHandle = THandle<GameObjectState>;
} // namespace game
