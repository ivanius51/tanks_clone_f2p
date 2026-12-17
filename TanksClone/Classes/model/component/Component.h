#pragma once

#include "model/render/Attachment.h"

namespace game::model
{
/**
 * A small piece of an object's rules that owns its own state (ammo, concealment, weapon rack, ...), like an actor
 * component. It is ticked with its owner and can describe what a view should show for it as attachments; it never
 * touches a view itself.
 */
class IComponent
{
public:
	virtual ~IComponent() = default;

	virtual void Tick([[maybe_unused]] float InDelta) {}
	/** Adds or updates the attachments this component stands for. */
	virtual void Describe([[maybe_unused]] AttachmentSet& OutAttachments) const {}
};
} // namespace game::model
