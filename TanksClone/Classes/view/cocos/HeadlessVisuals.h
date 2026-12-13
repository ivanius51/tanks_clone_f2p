#pragma once

namespace game::view::cocos
{
/**
 * When on, object visuals are plain Cocos nodes that only carry position, rotation, scale and the size of their texture frame:
 * no sprites, shadows, animations, effects or wall drawing. The scene and window stay, so a level runs as usual without the render cost.
 */
inline bool& HeadlessVisualsFlag()
{
	static bool bHeadless{ false };
	return bHeadless;
}

inline bool AreVisualsHeadless()
{
	return HeadlessVisualsFlag();
}

inline void SetHeadlessVisuals(const bool bInHeadless)
{
	HeadlessVisualsFlag() = bInHeadless;
}
} // namespace game::view::cocos
