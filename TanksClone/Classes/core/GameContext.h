#pragma once

#include <chrono>
#include <cstddef>

#include "templates/TContainers.h"
#include "templates/TManagerSet.h"
#include "templates/TTypeList.h"
#include "templates/TTemplateHelper.h"

namespace game
{
namespace ports
{
	class IAudioOutput;
	class IDisplay;
	class IFileSource;
	class IInputSource;
	class IStorage;
}

namespace view::cocos
{
	class CocosAudioOutput;
	class CocosClockDriver;
	class CocosDisplay;
	class CocosFileSource;
	class CocosKeyboardInput;
	class CocosStorage;
	class CocosViewFactory;
}

namespace model
{
	class GameEvents;
	class Scheduler;
	class TimerManager;
	class SimulationClock;
}

class AudioManager;
class MusicManager;
class BuffCatalog;
class CommandsManager;
class ConfigReader;
class EnemyCatalog;
class HoverManager;
class InputManager;
class PlayerInputController;
class ObjectsFactory;
class PhysicsManager;
class ProfileManager;
class ResourceManager;
class StringsManager;
class UiStyle;
class UpgradeManager;
class AchievementManager;
class DifficultyManager;
class LevelLegendManager;
class GroundManager;
class DepthLook;
class SpriteLight;
class ResourceManifest;

class Vehicle;

using PortAdapters = TTypeList<view::cocos::CocosStorage, view::cocos::CocosAudioOutput, view::cocos::CocosKeyboardInput,
	view::cocos::CocosViewFactory, view::cocos::CocosFileSource, view::cocos::CocosDisplay>;

using GameManagers = TTypeList<
	model::SimulationClock, model::Scheduler, model::TimerManager, model::GameEvents,
	view::cocos::CocosClockDriver, ConfigReader, StringsManager, ProfileManager, ResourceManager, UiStyle,
	AudioManager, MusicManager,
	BuffCatalog, EnemyCatalog,
	AchievementManager, DifficultyManager, LevelLegendManager, GroundManager, DepthLook, SpriteLight, UpgradeManager, PhysicsManager, ObjectsFactory, CommandsManager,
	InputManager, HoverManager, PlayerInputController,
	ResourceManifest>;

/** Managers with a Tick(float InDeltaMs, std::chrono::microseconds InBudget) that GameContext::Tick calls once per frame, in this order. */
using TickableManagers = TTypeList<model::SimulationClock, model::Scheduler, model::TimerManager>;
static_assert(IsSubsetOfTypeList_v<TickableManagers, GameManagers>, "a tickable manager must be in GameManagers");

/**
 * Owns every game manager and their lifetime. The entry point owns the context; the platform layer calls
 * Initialize() once the engine runs and Shutdown() before the engine is torn down.
 * The ports (storage, audio output, input) are reached through the getters below.
 * Get() is the single global access point, for the View and code not yet migrated; the Model takes its
 * dependencies explicitly.
 */
class GameContext : public FNonCopyableNonMovable
{
public:
	GameContext();
	~GameContext();

	static GameContext& Get();
	/** The main player (slot 0). */
	static Vehicle* GetPlayer();
	/** The tank of a slot, or null when the slot is empty or dead and gone. */
	static Vehicle* GetPlayer(std::size_t InSlot);
	/** The tanks of all filled slots, slot order. */
	static TArray<Vehicle*> GetPlayers();

	/**
	 * The model's own frame update, engine free: advances the simulation clock, runs the scheduled events that are due
	 * and the timers: it calls Tick on every manager of TickableManagers. The engine only has to call it once per frame
	 * with the (scaled) frame time in milliseconds.
	 * InBudget limits the wall time of the whole tick: every manager gets what the ones before it left, and one that can
	 * split its work (scheduler, timers) stops at it and continues next frame.
	 */
	void Tick(float InDeltaMs, std::chrono::microseconds InBudget = std::chrono::microseconds::max());
	void Initialize();
	void Shutdown();
	bool IsInitialized() const;

	ports::IStorage& GetStorage() const;
	ports::IFileSource& GetFileSource() const;
	ports::IDisplay& GetDisplay() const;
	ports::IAudioOutput& GetAudioOutput() const;
	ports::IInputSource& GetInputSource() const;
	/** Uses this source for input instead of the engine's keyboard (a run with no window); null goes back. The caller keeps it alive and re-attaches the input manager. */
	void SetInputSource(ports::IInputSource* InSource) { InputOverride = InSource; }

	template <typename TManager>
	static TManager& Get()
	{
		return GameContext::Get().GetManager<TManager>();
	}

	template <typename TManager>
	TManager& GetManager() const
	{
		if constexpr (GameManagers::Contains<TManager>)
		{
			return Managers.Get<TManager>();
		}
		else if constexpr (PortAdapters::Contains<TManager>)
		{
			return Adapters.Get<TManager>();
		}
		else
		{
			static_assert(TAlwaysFalse<TManager>, "TManager is not registered in GameManagers or PortAdapters");
		}
	}

private:
	TManagerSet<PortAdapters> Adapters;
	ports::IInputSource* InputOverride{ nullptr };
	TManagerSet<GameManagers> Managers;
};
} // namespace game
