#pragma once

namespace game::model
{
/** How long a pickup lies on the map and when it blinks before it vanishes; a lifetime of 0 means it never vanishes. */
class PickupLifetime
{
public:
	/** Seconds shown as left for a pickup that never vanishes. */
	static constexpr float NeverVanishes{ 999.0f };

	void Configure(float InLifetime, float InBlinkTime, float InBlinkPeriod);

	/** Advances the age; false once the pickup has run out. */
	bool Tick(float InDelta);
	bool IsLimited() const { return Lifetime > 0.0f; }
	/** False during the dark half of a blink in the last seconds. */
	bool IsVisible() const;
	float GetSecondsLeft() const;

private:
	float Lifetime{ 0.0f };
	float BlinkTime{ 0.0f };
	float BlinkPeriod{ 0.15f };
	float Age{ 0.0f };
};
} // namespace game::model
