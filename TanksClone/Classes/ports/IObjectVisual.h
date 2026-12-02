#pragma once

#include "model/base/MathTypes.h"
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
	/** Size of the visible content in pixels before scaling. */
	virtual model::Vec2f GetSize() const = 0;
	virtual model::Vec2f GetScale() const = 0;
	virtual bool IsRunning() const = 0;
	virtual void RemoveFromParentLater() = 0;
	virtual void ScheduleUpdate(const TFunction<void(float)>& InUpdate) = 0;
	virtual void UnscheduleUpdate() = 0;
	virtual void SetOnDetached(const TFunction<void()>& InOnDetached) = 0;
	virtual void Release() = 0;
};
} // namespace game::ports
