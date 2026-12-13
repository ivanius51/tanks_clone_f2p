#include "core/GameContext.h"

#include <algorithm>
#include <cassert>

#include "core/ConfigReader.h"
#include "game/control/CommandsManager.h"
#include "model/player/PlayerSlots.h"
#include "game/components/Buff.h"
#include "game/level/EnemyCatalog.h"
#include "game/control/PlayerInputController.h"
#include "platform/cocos/CocosAudioOutput.h"
#include "platform/cocos/CocosClockDriver.h"
#include "platform/cocos/CocosKeyboardInput.h"
#include "platform/cocos/CocosStorage.h"
#include "platform/cocos/CocosDisplay.h"
#include "platform/cocos/CocosFileSource.h"
#include "game/ObjectsFactory.h"
#include "game/PhysicsManager.h"
#include "model/combat/GameEvents.h"
#include "model/base/Scheduler.h"
#include "model/base/SimulationClock.h"
#include "model/base/TimerManager.h"
#include "services/AudioManager.h"
#include "services/MusicManager.h"
#include "ui/HoverManager.h"
#include "services/InputManager.h"
#include "services/ProfileManager.h"
#include "services/ResourceManager.h"
#include "services/StringsManager.h"
#include "services/UiStyle.h"
#include "services/AchievementManager.h"
#include "services/DifficultyManager.h"
#include "services/DepthLook.h"
#include "view/cocos/fx/SpriteLight.h"
#include "services/GroundManager.h"
#include "services/LevelLegendManager.h"
#include "services/UpgradeManager.h"
#include "game/objects/Vehicle.h"
#include "core/GameConstants.h"
#include "view/cocos/CocosViewFactory.h"
#include "game/ResourceManifest.h"

namespace game
{
namespace
{
	GameContext* GCurrent{ nullptr };
}

GameContext::GameContext()
{
	assert(GCurrent == nullptr && "only one game context exists at a time");
	GCurrent = this;
}

GameContext::~GameContext()
{
	Shutdown();
	GCurrent = nullptr;
}

GameContext& GameContext::Get()
{
	assert(GCurrent != nullptr && "the entry point owns the game context");
	return *GCurrent;
}

Vehicle* GameContext::GetPlayer()
{
	return GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(PlayerName.View()).Get();
}

Vehicle* GameContext::GetPlayer(const std::size_t InSlot)
{
	if (InSlot == 0)
	{
		return GetPlayer();
	}
	const std::string_view Name{ model::PlayerNameFor(InSlot) };
	return Name.empty() ? nullptr : GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(Name).Get();
}

TArray<Vehicle*> GameContext::GetPlayers()
{
	TArray<Vehicle*> Players;
	for (std::size_t Slot = 0; Slot < model::MaxPlayerSlots; ++Slot)
	{
		if (Vehicle* const Tank = GetPlayer(Slot))
		{
			Players.PushBack(Tank);
		}
	}
	return Players;
}

void GameContext::Tick(const float InDeltaMs, const std::chrono::microseconds InBudget)
{
	const auto Start{ std::chrono::steady_clock::now() };
	TickableManagers::ForEach([this, InDeltaMs, InBudget, Start](auto InTag)
		{
				std::chrono::microseconds Left{ InBudget };
				if (InBudget != std::chrono::microseconds::max())
				{
					Left = std::max(std::chrono::microseconds(0), InBudget - std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - Start));
				}
				GetManager<typename decltype(InTag)::Type>().Tick(InDeltaMs, Left); });
}

void GameContext::Initialize()
{
	Adapters.Create();
	Managers.Create();
	GetManager<ObjectsFactory>().SetViewFactory(GetManager<view::cocos::CocosViewFactory>());
	GetManager<model::Scheduler>().SetClock(&GetManager<model::SimulationClock>());
	GetManager<model::TimerManager>().SetClock(&GetManager<model::SimulationClock>());
}

void GameContext::Shutdown()
{
	Managers.Destroy();
	Adapters.Destroy();
}

bool GameContext::IsInitialized() const
{
	return Managers.IsCreated();
}

ports::IFileSource& GameContext::GetFileSource() const
{
	return Adapters.Get<view::cocos::CocosFileSource>();
}

ports::IDisplay& GameContext::GetDisplay() const
{
	return Adapters.Get<view::cocos::CocosDisplay>();
}

ports::IStorage& GameContext::GetStorage() const
{
	return Adapters.Get<view::cocos::CocosStorage>();
}

ports::IAudioOutput& GameContext::GetAudioOutput() const
{
	return Adapters.Get<view::cocos::CocosAudioOutput>();
}

ports::IInputSource& GameContext::GetInputSource() const
{
	if (InputOverride)
	{
		return *InputOverride;
	}
	return Adapters.Get<view::cocos::CocosKeyboardInput>();
}

} // namespace game
