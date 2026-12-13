#pragma once

#include "cocos2d.h"

#include "model/replay/GhostTrack.h"

namespace game
{
class ReplaySession;
class Vehicle;
} // namespace game

namespace game::view::cocos
{
/** Records where the player drove and, during a playback, shows every earlier attempt at once. */
class GhostTrails
{
public:
	/** The layer the earlier attempts are drawn on. */
	void SetLayer(cocos2d::DrawNode* InLayer) { GhostLayer = InLayer; }
	void Update(const ReplaySession* InReplay, float InNow, const Vehicle* InPlayer);
	/** Keeps the attempt just made; nothing for a playback. */
	void Store(const ReplaySession* InReplay);

private:
	model::GhostTrack Ghost;
	cocos2d::DrawNode* GhostLayer{ nullptr };
};
} // namespace game::view::cocos
