#pragma once

#include "model/component/Component.h"
#include "templates/TContainers.h"

namespace game::model
{
/**
 * The components of one object, ticked in registration order. It does not own them: the owner keeps them as members
 * and registers each once, so the set must not outlive them. Any object kind (tank, pickup, shell) can use it.
 */
class ComponentSet
{
public:
	/** Registers a component; a null or already registered one is ignored. */
	void Register(IComponent* InComponent);

	void Tick(float InDelta);
	void Describe(AttachmentSet& OutAttachments) const;

	int GetCount() const { return static_cast<int>(All.Size()); }

private:
	TArray<IComponent*> All;
};
} // namespace game::model
