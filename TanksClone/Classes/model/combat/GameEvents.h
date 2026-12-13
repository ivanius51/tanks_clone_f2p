#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TStoredString.h"

namespace game::model
{
/** One thing that happened: its name ("pickup.taken", "enemy.spawned") and the game time it was reported. */
struct GameEvent
{
	FTransientString Name;
	double Time{ 0.0 };
	/** Who it happened to (an object id of the level), 0 when it belongs to no one. */
	std::uint64_t Subject{ 0 };
};

/**
 * The log of what happened in the current level, reported by the game code and read by whoever reacts: level scripts
 * ("until": "pickup.taken"), achievements, the bot, tests. Engine free; Clear starts a new level.
 */
class GameEvents
{
public:
	using Listener = TFunction<void(const GameEvent&)>;
	using ListenerId = std::uint32_t;

	void Emit(std::string_view InName, double InTime, std::uint64_t InSubject = 0);
	/** Calls the listener for every later event of that name (and, with a subject, only for that subject's). */
	ListenerId Listen(std::string_view InName, Listener InListener, std::uint64_t InSubject = 0);
	void Unlisten(ListenerId InId);
	void Clear();

	bool Has(std::string_view InName) const;
	int GetCount(std::string_view InName) const;
	const TArray<GameEvent>& GetLog() const;

private:
	struct Subscription
	{
		ListenerId Id{ 0 };
		FTransientString Name;
		std::uint64_t Subject{ 0 };
		Listener Call;
	};

	TArray<GameEvent> Log;
	TArray<Subscription> Subscriptions;
	ListenerId NextId{ 1 };
	TMap<FTransientString, int> Counts;
};
} // namespace game::model
