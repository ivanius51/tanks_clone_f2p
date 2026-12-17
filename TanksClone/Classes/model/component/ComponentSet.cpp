#include "model/component/ComponentSet.h"

namespace game::model
{

void ComponentSet::Register(IComponent* const InComponent)
{
	if (InComponent == nullptr)
	{
		return;
	}
	for (const IComponent* const Existing : All)
	{
		if (Existing == InComponent)
		{
			return;
		}
	}
	All.PushBack(InComponent);
}

void ComponentSet::Tick(const float InDelta)
{
	for (IComponent* const Component : All)
	{
		Component->Tick(InDelta);
	}
}

void ComponentSet::Describe(AttachmentSet& OutAttachments) const
{
	for (const IComponent* const Component : All)
	{
		Component->Describe(OutAttachments);
	}
}

} // namespace game::model
