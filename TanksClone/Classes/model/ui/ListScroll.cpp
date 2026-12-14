#include "model/ui/ListScroll.h"

#include <algorithm>

namespace game::model
{

int ClampScroll(const int InFirst, const int InCount, const int InVisible)
{
	return std::clamp(InFirst, 0, std::max(0, InCount - std::max(InVisible, 0)));
}

ListWindow ClipList(const int InFirst, const int InCount, const int InVisible)
{
	const int First{ ClampScroll(InFirst, InCount, InVisible) };
	return { First, std::min(InCount, First + std::max(InVisible, 0)) };
}

} // namespace game::model
