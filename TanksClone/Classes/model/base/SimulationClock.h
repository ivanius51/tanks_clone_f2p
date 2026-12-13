#pragma once

#include <chrono>
#include <cstdint>

#include "templates/TTemplateHelper.h"

namespace game::model
{
/**
 * Unified simulation clock owned by GameContext:
 * - RuntimeSeconds : Unpaused real time since start (menus, UI animations, paused timers, loading screens).
 * - GameplaySeconds: Scaled, pause-aware simulation time (cooldowns, buffs, physics).
 * - GameplayTick   : Deterministic integer step counter (replays, input history, GameEvents).
 */
class SimulationClock : public FNonCopyableNonMovable
{
public:
	/** The tickable-manager entry: advances gameplay time by a frame time in milliseconds. */
	void Tick(const float InDeltaMs, std::chrono::microseconds /*InBudget*/) noexcept
	{
		if (InDeltaMs <= 0.0f)
		{
			return;
		}
		const float Scaled{ InDeltaMs / 1000.0f * TimeScale };
		Advance(Scaled);
		UiSeconds += static_cast<double>(Scaled);
	}

	/** Slows down or speeds up both the gameplay and the UI time. */
	void SetTimeScale(const float InTimeScale) noexcept { TimeScale = InTimeScale < 0.0f ? 0.0f : InTimeScale; }
	float GetTimeScale() const noexcept { return TimeScale; }

	/** Jumps the gameplay time ahead (fast forward); the UI time is not touched, so UI timers and animations do not jump. */
	void SkipGameplay(const double InSeconds) noexcept
	{
		if (InSeconds > 0.0)
		{
			GameplaySeconds += InSeconds;
			++GameplayTick;
		}
	}

	/** UI and animation time: scaled like the gameplay time, never skipped. */
	double GetUiSeconds() const noexcept { return UiSeconds; }

	void Advance(const float InScaledDelta) noexcept
	{
		if (InScaledDelta <= 0.0f)
		{
			return;
		}
		GameplaySeconds += static_cast<double>(InScaledDelta);
		++GameplayTick;
	}

	void ResetGameplay() noexcept
	{
		GameplaySeconds = 0.0;
		GameplayTick = 0;
	}

	// Gameplay time (pauses when game is paused, affected by time scale)
	double GetNow() const noexcept { return GameplaySeconds; }
	double GetGameplaySeconds() const noexcept { return GameplaySeconds; }
	std::uint64_t GetGameplayTick() const noexcept { return GameplayTick; }

	// Total runtime including menus and pauses
	// Read from the monotonic system clock, so it is right on any thread and needs no per-frame update.
	double GetRuntimeSeconds() const noexcept
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
	}

private:
	double GameplaySeconds{ 0.0 };
	double UiSeconds{ 0.0 };
	float TimeScale{ 1.0f };
	std::chrono::steady_clock::time_point Start{ std::chrono::steady_clock::now() };
	std::uint64_t GameplayTick{ 0 };
};
} // namespace game::model