#pragma once

#include <string>

#include "core/GameConstants.h"
#include "game/control/PlayerInputController.h"
#include "game/level/EnemySpawner.h"
#include "game/objects/GameObjectFwd.h"
#include "game/level/SceneScript.h"
#include "model/player/PlayerSlots.h"
#include "model/player/SeatLoadout.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TUniquePtr.h"

namespace game
{
class BattleDirector;
}

namespace game::model
{
struct GameSession;
}

namespace game
{
/**
 * The rules of a running level that need no scene: the physics frame, the objects' update, and the spawner and
 * script that decide waves and the win. The scene (or a plain loop with no window) calls the three steps in this order
 * each frame and puts its own work (camera, bot, lights) between them. Engine free.
 */
class LevelSimulation
{
public:
	LevelSimulation(TUniquePtr<EnemySpawner>& InSpawner, TUniquePtr<SceneScript>& InScript)
		: Spawner(InSpawner)
		, Script(InScript)
	{
	}

	/** What the level needs from outside to start: where it is, who watches it, and what the view does for it. */
	struct StartInfo
	{
		ports::FViewLayer World;
		model::RectF Playfield;
		const LevelData* Level{ nullptr };
		const TMap<char, TArray<model::Vec2f>>* EnemySpawns = nullptr;
		model::GameSession* Session{ nullptr };
		BattleDirector* Director{ nullptr };
		/** Shows a line of text to the player (level name, waves, script captions); the text is already translated. */
		TFunction<void(const std::string&)> ShowBanner;
		/** The player's tank, or null. */
		TFunction<const Vehicle*()> GetPlayer;
		/** The level script ended the level: won or lost. */
		TFunction<void(bool)> EndLevel;
		/** While recording: a secondary player's seat was taken or given up, and that player's commands. */
		TFunction<void(std::size_t, bool)> RecordSlot;
		TFunction<void(std::size_t, model::ECommandType)> RecordSlotCommand;
		/** What a secondary seat's tank gets; without it the tank is a plain one. */
		TFunction<model::SeatLoadout(std::size_t)> GetLoadout;
		/** A secondary seat's human lost the tank. */
		TFunction<void(std::size_t)> OnSeatDied;
	};

	/** Scales the waves by the difficulty, then makes the spawner and the script and wires them to the session and the director. */
	void Start(StartInfo InInfo);

	/**
	 * Creates the player's tank at the position with the seat's loadout. Null when the tank could not be made. The caller
	 * reacts to its death.
	 */
	Vehicle* SpawnPlayer(ports::FViewLayer InWorld, const model::RectF& InBounds, const model::Vec2f& InPosition, const model::SeatLoadout& InLoadout);
	/** Upgrades, then damage (a lower maximum of health and ammo, so healing stops at it too), then colours. */
	static void ApplyLoadout(Vehicle& InTank, const model::SeatLoadout& InLoadout);
	/** The computer-driven friend of the player: a tank of the player's team whose own bot brain drives it. */
	Vehicle* SpawnAlly(ports::FViewLayer InWorld, const model::RectF& InBounds, const model::Vec2f& InPosition);

	/** A player sits in the seat now (their pad may be lost). */
	bool IsSlotPresent(const std::size_t InSlot) const { return bSlotPresent[InSlot]; }
	/** A tank a human of the players' team still drives (the given one not counted): the level goes on while there is one. */
	static bool HasLiveHuman(const GameObjectState* InExcept = nullptr);

	/** Playback: the secondary seats and their commands come from the recording, not from the devices. */
	void UseRecordedSlots() { bRecordedSlots = true; }
	void SetRecordedSlot(std::size_t InSlot, bool bInTaken);
	void ControlSlot(std::size_t InSlot, model::ECommandType InCommand);

	/** Starts the physics frame. */
	void BeginFrame();
	/** How fast the world runs now (slow motion). */
	float GetWorldScale() const;
	/** Updates every object by the real frame time (each applies the world scale itself). */
	void UpdateObjects(float InDelta);
	/** Waves and the script, by world time; the level is won when the spawner has nothing left. Returns true when this call won it. */
	bool UpdateRules(float InWorldDelta);
	/**
	 * Makes the player tanks match the input routing (local co-op): a slot that took a device gets a tank beside the main player
	 * (a second human, drawn in the slot colour); a slot given up hands its tank to the AI; a slot that comes back takes it again.
	 */
	void UpdateSlotTanks();
	/** Puts the ally beside the player when an ally pickup was collected since the last call, if no ally fights already. */
	void UpdateAllyCalls();

private:
	/** The first free tile around the main player; false when there is none (or no player). */
	bool FindSpotBesidePlayer(model::Vec2f& OutPoint) const;

	StartInfo Info;
	/** A controller per secondary slot, made when the slot is first taken, and whether its tank was made for this binding. */
	TUniquePtr<PlayerInputController> SlotControllers[model::MaxPlayerSlots];
	bool bSlotSpawned[model::MaxPlayerSlots] = {};
	bool bSlotPresent[model::MaxPlayerSlots] = {};
	/** A seat whose tank was destroyed gets no new one before the next level. */
	bool bSeatDied[model::MaxPlayerSlots] = {};
	bool bRecordedSlots{ false };
	int AllyCallsSeen{ 0 };
	TUniquePtr<EnemySpawner>& Spawner;
	TUniquePtr<SceneScript>& Script;
};
} // namespace game
