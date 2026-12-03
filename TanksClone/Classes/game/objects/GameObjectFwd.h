#pragma once

namespace game::viewmodel
{
class GameObjectState;
}

namespace game
{
/** The gameplay object is the view-state itself: it holds no engine node, the factory builds the visual and hands it over. */
using GameObject = viewmodel::GameObjectState;
} // namespace game
