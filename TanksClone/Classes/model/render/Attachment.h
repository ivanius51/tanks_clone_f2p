#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "templates/TFunction.h"

namespace game::model
{
/** A part fastened to an object at a named socket: a shield bubble, a turret. The view decides how it looks. */
struct Attachment
{
	std::string Id;
	/** What it is: "shield", "turret". The view maps a kind to its drawing. */
	std::string Kind;
	std::string Socket{ "center" };
	/** Kind-specific data, e.g. the texture path the turret frames derive from. */
	std::string Param;
	/** Kind-specific look, e.g. the weapon id of a turret. */
	std::string Variant;
	bool bActive{ true };
};

/** The attachments of one object. Changes are reported so a view can follow; with no listener nothing is drawn. */
class AttachmentSet
{
public:
	enum class EChange
	{
		Added,
		Active,
		Variant,
		Pulse
	};

	using FListener = TFunction<void(const Attachment&, EChange)>;

	void SetListener(const FListener& InListener) { Listener = InListener; }

	void Add(const Attachment& InAttachment)
	{
		if (Attachment* const Existing = FindMutable(InAttachment.Id))
		{
			const bool bSame{ Existing->Kind == InAttachment.Kind && Existing->Socket == InAttachment.Socket
							  && Existing->Param == InAttachment.Param && Existing->Variant == InAttachment.Variant && Existing->bActive == InAttachment.bActive };
			*Existing = InAttachment;
			if (bSame)
			{
				return;
			}
		}
		else
		{
			Items.push_back(InAttachment);
		}
		Notify(InAttachment.Id, EChange::Added);
	}

	void SetActive(const std::string& InId, const bool bInActive)
	{
		Attachment* const Item = FindMutable(InId);
		if (Item && Item->bActive != bInActive)
		{
			Item->bActive = bInActive;
			Notify(InId, EChange::Active);
		}
	}

	void SetVariant(const std::string& InId, const std::string& InVariant)
	{
		Attachment* const Item = FindMutable(InId);
		if (Item && Item->Variant != InVariant)
		{
			Item->Variant = InVariant;
			Notify(InId, EChange::Variant);
		}
	}

	/** A one-off reaction (a shield flash on a hit) or a per-frame refresh (shadow, light); it changes no state. */
	void Pulse(const std::string& InId)
	{
		Notify(InId, EChange::Pulse);
	}

	void Clear() { Items.clear(); }

	const Attachment* Find(const std::string& InId) const
	{
		const auto It = std::find_if(Items.begin(), Items.end(), [&](const Attachment& InItem)
			{ return InItem.Id == InId; });
		return It == Items.end() ? nullptr : &*It;
	}

	const std::vector<Attachment>& GetAll() const { return Items; }

private:
	Attachment* FindMutable(const std::string& InId)
	{
		return const_cast<Attachment*>(static_cast<const AttachmentSet*>(this)->Find(InId));
	}

	void Notify(const std::string& InId, const EChange InChange) const
	{
		const Attachment* const Item = Find(InId);
		if (Item && Listener)
		{
			Listener(*Item, InChange);
		}
	}

	std::vector<Attachment> Items;
	FListener Listener;
};
} // namespace game::model
