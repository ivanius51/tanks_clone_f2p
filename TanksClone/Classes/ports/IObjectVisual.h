#pragma once

#include "model/base/MathTypes.h"
#include "model/physics/CellGrid.h"
#include "templates/TContainers.h"
#include <cstdint>
#include <string_view>

#include "model/render/Attachment.h"
#include "model/render/EffectStyle.h"
#include "templates/TFunction.h"

namespace game::ports
{
/** Renderer-neutral operations required by an object state to control its visual. */
class IObjectVisual
{
public:
	virtual ~IObjectVisual() = default;

	virtual void SetPosition(const model::Vec2f& InPosition) = 0;
	virtual model::Vec2f GetPosition() const = 0;
	virtual void SetRotation(float InRotation) = 0;
	virtual float GetRotation() const = 0;
	virtual void SetVisible(bool bInVisible) = 0;
	/** Hides the visual while the camera does not see it; it comes back as it was. A visual may ignore this. */
	virtual void SetCulled(bool) {}
	/** Size of the visible content in pixels before scaling. */
	virtual model::Vec2f GetSize() const = 0;
	virtual model::Vec2f GetScale() const = 0;
	/** Fades the whole visual, nested layers included; 1 is opaque. */
	/** Where a point of the object (a muzzle) shows on screen once the visual is tilted; the point itself when it is not. */
	virtual model::Vec2f GetScreenPoint(const model::Vec2f& InPoint) const = 0;
	virtual void SetScale(float InScale) = 0;
	/** Non-uniform scale, e.g. fitting a texture to a square of tiles. */
	virtual void SetScaleXY(const model::Vec2f& InScale) { SetScale(InScale.X); }
	/** Speeds up or slows the frame animation of the visual itself (empty layer) or of a named child layer such as a track. */
	virtual void SetAnimationSpeed(std::string_view InLayer, float InSpeed) = 0;
	virtual void SetOpacity(float InOpacity) = 0;
	virtual bool IsRunning() const = 0;
	/** True once the visual sits in a layer; effects spawn beside it there. */
	virtual bool HasParent() const = 0;
	virtual void PlayEffect(std::string_view InEffectId, const model::Vec2f& InPosition, const model::Vec2f& InShotDirection, const model::EffectStyle& InStyle) = 0;
	virtual void PlayExplosion(const model::Vec2f& InPosition, bool bInBig) = 0;
	virtual void PlayRepairPulse(const model::Vec2f& InPosition) = 0;
	/** The body jerks back from a shot fired along InShotDirection; a visual that cannot move parts ignores it. */
	virtual void PlayRecoil(const model::Vec2f& InShotDirection) {}
	/** Shows, updates or pulses a part fastened to the object; a visual may ignore kinds it cannot draw. */
	virtual void ApplyAttachment(const model::Attachment& InAttachment, model::AttachmentSet::EChange InChange) = 0;
	virtual void RemoveFromParentLater() = 0;

	/** A tank's readable state: damage, lamp, smoke, dirt, tracks. Visuals that draw no tank ignore these. */
	virtual void RefreshTankLook() {}
	virtual void PlayTankHit(const model::Vec2f& InShotDirection) {}
	virtual void PlayTankShot(const model::Vec2f& InMuzzle, const model::Vec2f& InDirection, const model::EffectStyle& InFlash) {}
	/** The tank blows apart; InWreck shows the wreck it leaves, or is null when it leaves none. */
	virtual void PlayTankDestroyed(IObjectVisual* InWreck) {}

	/** Draws a wall's standing cells; InBroken fly off along InHeading. Bit N of InOpenBelow: nothing stands under column N. */
	virtual void DrawWall(const model::CellGrid& InMask, bool bInMerged, const TArray<model::CellCoord>& InBroken, const model::Vec2f& InHeading, std::uint32_t InOpenBelow) {}
	virtual void ThrowWallDebris() {}
	/** The wall is about to blow up: it glows hotter over InSeconds. */
	virtual void PlayHeating(float InSeconds) {}
	/** The wall shows a front face where nothing stands below it, so it has to know what does. */
	virtual bool ShowsOpenSides() const { return false; }
	/** A building shows its roof and inside: the roof tears open as the health share drops. */
	virtual void DrawBuilding(float InHealthShare, int InSeed) {}
	/** Runs InAction every InInterval seconds for as long as the visual lives; the key names the timer, a second call with it replaces the first. */
	virtual void ScheduleRepeating(std::string_view, float, const TFunction<void()>&) {}
	virtual void ScheduleUpdate(const TFunction<void(float)>& InUpdate) = 0;
	virtual void UnscheduleUpdate() = 0;
	virtual void SetOnDetached(const TFunction<void()>& InOnDetached) = 0;
	virtual void Release() = 0;
};
} // namespace game::ports
