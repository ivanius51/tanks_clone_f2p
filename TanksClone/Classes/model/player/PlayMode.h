#pragma once

namespace game::model
{
/** How many people play and where: one global value. Only Solo and Local are in use for now; the rest are reserved. */
enum class PlayMode
{
	Solo,
	Local,
	Online,
	Count
};
} // namespace game::model
