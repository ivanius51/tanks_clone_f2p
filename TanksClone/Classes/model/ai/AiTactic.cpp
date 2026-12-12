#include "model/ai/AiTactic.h"

#include <array>

namespace game::model
{

namespace
{
	constexpr std::array<std::string_view, static_cast<size_t>(EAiTactic::Count)> GNames = {
		"wander", "chase", "flank", "pin", "retreat", "guard drop", "attack base", "hunt camper", "dodge", "cover", "fake turn"
	};
	static_assert(static_cast<size_t>(EAiTactic::FakeTurn) + 1 == static_cast<size_t>(EAiTactic::Count), "GNames follows EAiTactic");
}

std::string_view GetTacticName(const EAiTactic InTactic)
{
	return InTactic < EAiTactic::Count ? GNames[static_cast<size_t>(InTactic)] : std::string_view();
}

} // namespace game::model
