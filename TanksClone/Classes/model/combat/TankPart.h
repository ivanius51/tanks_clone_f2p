#pragma once

#include "model/render/Attachment.h"

namespace game::model
{
/**
 * A small piece of a tank's rules that owns its own state (ammo, concealment, ...). A part is ticked with the tank
 * and can describe what a view should show for it as attachments; it never touches a view itself.
 */
class ITankPart
{
public:
	virtual ~ITankPart() = default;

	virtual void Tick([[maybe_unused]] float InDelta) {}
	/** Adds or updates the attachments this part stands for. */
	virtual void Describe([[maybe_unused]] AttachmentSet& OutAttachments) const {}
};
} // namespace game::model
