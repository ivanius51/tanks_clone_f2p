#pragma once

namespace game::model
{
/**
 * The bookkeeping of one shell in the air: its age against a lifetime, the distance it has gone against a range,
 * the bounces it has left and its health in a clash with other shells. A lifetime or range of 0 means no limit.
 */
class ShellFlight
{
public:
	void Reset() { *this = ShellFlight(); }

	void SetLifetime(const float InSeconds) { Lifetime = InSeconds; }
	void SetRange(const float InDistance) { Range = InDistance; }
	void SetBouncesLeft(const int InBounces) { BouncesLeft = InBounces; }
	void SetClashHealth(const int InHealth) { ClashHealth = InHealth; }

	/** Adds time; true when the lifetime has run out. */
	bool AdvanceAge(float InDelta);
	void AddTravel(const float InDistance) { Travelled += InDistance; }
	bool IsRangeReached() const { return Range > 0.0f && Travelled >= Range; }

	float GetAge() const { return Age; }
	float GetRange() const { return Range; }
	int GetBouncesLeft() const { return BouncesLeft; }
	int GetClashHealth() const { return ClashHealth; }

private:
	float Lifetime{ 0.0f };
	float Age{ 0.0f };
	float Range{ 0.0f };
	float Travelled{ 0.0f };
	int BouncesLeft{ 0 };
	int ClashHealth{ 1 };
};
} // namespace game::model
