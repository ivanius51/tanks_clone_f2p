#pragma once

#include <string_view>

#include "model/base/MathTypes.h"
#include "model/render/EffectStyle.h"

namespace game::ports
{
class IObjectVisual;

/**
 * Something a view should show for one object: an effect, an explosion, a tank's reaction. The game says what happened
 * and where; how it looks is up to the view. An event is delivered at once, so its text may point at the sender's
 * strings; a receiver that keeps an event copies them.
 */
struct PresentationEvent
{
	enum class EKind
	{
		Effect,
		Explosion,
		RepairPulse,
		/** The body jerks back from a shot fired along Direction. */
		Recoil,
		/** A tank took a hit that arrived along Direction. */
		TankHit,
		/** A tank fired: Position is the muzzle on screen, Direction the shot, Style the flash. */
		TankShot,
		/** A tank blew apart; Wreck shows what it leaves, or is null. */
		TankDestroyed
	};

	EKind Kind{ EKind::Effect };
	std::string_view EffectId;
	model::Vec2f Position;
	model::Vec2f Direction;
	model::EffectStyle Style;
	bool bBig{ false };
	IObjectVisual* Wreck{ nullptr };

	static PresentationEvent MakeEffect(const std::string_view InEffectId, const model::Vec2f& InPosition, const model::Vec2f& InShotDirection, const model::EffectStyle& InStyle)
	{
		PresentationEvent Event;
		Event.Kind = EKind::Effect;
		Event.EffectId = InEffectId;
		Event.Position = InPosition;
		Event.Direction = InShotDirection;
		Event.Style = InStyle;
		return Event;
	}
	static PresentationEvent MakeExplosion(const model::Vec2f& InPosition, const bool bInBig)
	{
		PresentationEvent Event;
		Event.Kind = EKind::Explosion;
		Event.Position = InPosition;
		Event.bBig = bInBig;
		return Event;
	}
	static PresentationEvent MakeRepairPulse(const model::Vec2f& InPosition)
	{
		PresentationEvent Event;
		Event.Kind = EKind::RepairPulse;
		Event.Position = InPosition;
		return Event;
	}
	static PresentationEvent MakeRecoil(const model::Vec2f& InShotDirection)
	{
		PresentationEvent Event;
		Event.Kind = EKind::Recoil;
		Event.Direction = InShotDirection;
		return Event;
	}
	static PresentationEvent MakeTankHit(const model::Vec2f& InShotDirection)
	{
		PresentationEvent Event;
		Event.Kind = EKind::TankHit;
		Event.Direction = InShotDirection;
		return Event;
	}
	static PresentationEvent MakeTankShot(const model::Vec2f& InMuzzle, const model::Vec2f& InDirection, const model::EffectStyle& InFlash)
	{
		PresentationEvent Event;
		Event.Kind = EKind::TankShot;
		Event.Position = InMuzzle;
		Event.Direction = InDirection;
		Event.Style = InFlash;
		return Event;
	}
	static PresentationEvent MakeTankDestroyed(IObjectVisual* const InWreck)
	{
		PresentationEvent Event;
		Event.Kind = EKind::TankDestroyed;
		Event.Wreck = InWreck;
		return Event;
	}
};
} // namespace game::ports
