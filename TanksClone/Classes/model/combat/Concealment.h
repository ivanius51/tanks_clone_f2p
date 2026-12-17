#pragma once

#include "model/component/Component.h"

namespace game::model
{
/** Hiding in cover (tall grass): the tank is hard to see until it shoots, then stays revealed for a while. */
class Concealment final : public IComponent
{
public:
	/** What the ground under the tank gives; a sight of 0 means no cover. */
	void SetGround(float InSightTiles, float InOpacity, float InRevealTime);
	/** The tank fired: it shows itself for the reveal time. */
	void OnShot() { RevealTimer = RevealTime; }

	void Tick(float InDelta) override;
	void Describe(AttachmentSet& OutAttachments) const override;

	bool IsConcealed() const { return SightTiles > 0.0f && RevealTimer <= 0.0f; }
	float GetSightTiles() const { return SightTiles; }
	/** How opaque the tank is drawn now. */
	float GetOpacity() const { return IsConcealed() ? Opacity : 1.0f; }
	/** True once after the concealed state changed, so the view is told only then. */
	bool ConsumeChange();

private:
	float SightTiles{ 0.0f };
	float Opacity{ 1.0f };
	float RevealTime{ 0.0f };
	float RevealTimer{ 0.0f };
	bool bShown{ false };
};
} // namespace game::model
