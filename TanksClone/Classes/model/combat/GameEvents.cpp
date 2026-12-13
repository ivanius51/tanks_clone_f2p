#include "model/combat/GameEvents.h"
#include "templates/TContainers.h"

namespace game::model
{

void GameEvents::Emit(const std::string_view InName, const double InTime, const std::uint64_t InSubject)
{
	const FTransientString Name(InName);
	Log.PushBack({ Name, InTime, InSubject });
	++Counts[Name];
	// A listener may listen or unlisten from inside its call: go through a copy of the matching ones.
	TArray<Listener> Matching;
	for (const Subscription& Entry : Subscriptions)
	{
		if (Entry.Name == Name && (Entry.Subject == 0 || Entry.Subject == InSubject))
		{
			Matching.PushBack(Entry.Call);
		}
	}
	const GameEvent Event{ Name, InTime, InSubject };
	for (const Listener& Call : Matching)
	{
		Call(Event);
	}
}

GameEvents::ListenerId GameEvents::Listen(const std::string_view InName, Listener InListener, const std::uint64_t InSubject)
{
	const ListenerId Id{ NextId++ };
	Subscriptions.PushBack({ Id, FTransientString(InName), InSubject, std::move(InListener) });
	return Id;
}

void GameEvents::Unlisten(const ListenerId InId)
{
	for (std::size_t Index = 0; Index < Subscriptions.Size(); ++Index)
	{
		if (Subscriptions[Index].Id == InId)
		{
			Subscriptions.Erase(Subscriptions.begin() + Index);
			return;
		}
	}
}

void GameEvents::Clear()
{
	Log.Clear();
	Counts.Clear();
	Subscriptions.Clear();
}

bool GameEvents::Has(const std::string_view InName) const
{
	return GetCount(InName) > 0;
}

int GameEvents::GetCount(const std::string_view InName) const
{
	auto* const Found = Counts.Find(FTransientString::Find(InName));
	return Found ? *Found : 0;
}

const TArray<GameEvent>& GameEvents::GetLog() const
{
	return Log;
}

} // namespace game::model
