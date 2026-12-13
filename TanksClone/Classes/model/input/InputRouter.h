#pragma once

#include "model/input/DeviceRegistry.h"
#include "model/input/InputTypes.h"
#include "model/player/PlayMode.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game::model
{
/** What happened to a player slot. Slot 0 is the main player and is never Joined or Left. */
enum class SlotEvent
{
	Joined,
	/** Unbound for good: the game removes that player's tank (or hands it to the AI). */
	Left,
	/** The device was lost (a pad unplugged): the tank waits, its held actions are released. */
	Suspended,
	/** The same device came back and took the slot again. */
	Resumed
};

struct SlotChange
{
	std::size_t Slot{ 0 };
	DeviceId Device{ 0 };
	SlotEvent Event{ SlotEvent::Joined };
};

/**
 * Decides which player slot a pressed button belongs to.
 * The devices are fixed for now: the keyboard is split into two halves (arrows, Enter and Ctrl are one device, every
 * other key the WASD device) and a pad is the device of its pad number.
 *
 * Solo (the default): every device drives slot 0. Local: each bound device drives its own slot in gameplay; secondary
 * slots are ignored outside gameplay. An unbound device is ignored in gameplay (except that it can still pause).
 *
 * Joining, two ways (docs/UX_COOP_JOIN.md):
 *  - Listening: StartJoin() (the pause-menu button, or OnLevelStart with "PLAYERS: 2"). It has no timeout. The next press
 *    of a device that is not bound takes the next free slot, whatever button it is, so the joining device can never
 *    cancel itself. It ends only by joining or by CancelJoin() (the button again, mouse, touch) or by the main player's
 *    device pressing Escape or pad B (with a keyboard main player Escape cancels from either keyboard half). Other presses
 *    of the main device pass on to the menu, a secondary player's are ignored. With a keyboard main player the other
 *    half joins only with its movement keys (arrows or W A S D): Enter, Tab and the like are shared menu keys.
 *    When a level starts with PLAYERS 2 and no main device is known yet, the first device that presses becomes the
 *    main player's (slot 0), the next unbound one joins.
 *  - During play: an unbound pad pressing Start, or the keyboard half the main player never used pressing Enter (arrows)
 *    or Tab (WASD) joins after holding it for KeyboardJoinHold seconds (a tap is just a press), if "join during play" is on
 *    and the main player has played already.
 * The press that joins or cancels is consumed (RoutePress returns ConsumedPress).
 */
class InputRouter
{
public:
	using SlotSink = TFunction<void(const SlotChange&)>;

	/** RoutePress result: nobody gets the press (not a slot number). */
	static constexpr int IgnoredPress = -1;
	/** RoutePress result: the press joined or cancelled; the menu and the game must not see it. */
	static constexpr int ConsumedPress = -2;
	/** How long the free keyboard half holds Enter / Tab to join during play, so a single press cannot add a tank. */
	static constexpr float KeyboardJoinHold = 1.0f;

	static DeviceId DeviceOf(const InputButton& InButton);

	void SetSlotSink(const SlotSink& InSink);
	PlayMode GetMode() const;
	bool IsJoining() const;
	/** How many slots are bound to a device (1 in Solo). */
	std::size_t GetPlayerCount() const;
	DeviceId GetDeviceOfSlot(std::size_t InSlot) const;
	/** A device holds the slot, also while it is suspended (a lost pad). */
	bool IsSlotTaken(std::size_t InSlot) const { return Slots.IsTaken(InSlot); }

	/** Starts listening for another player's device. Slot 0 is bound to the main player's device. */
	void StartJoin();
	void CancelJoin();
	/** The co-op button: listens, or cancels when it already listens. */
	void ToggleJoin();
	/** "Join during play" setting, on by default. */
	void SetJoinDuringPlay(bool bInEnabled);
	bool IsJoinDuringPlay() const;
	/** The main menu's "PLAYERS: 1 / 2": with 2, OnLevelStart() opens the level already listening. */
	void SetPlayersAtStart(std::size_t InCount);
	std::size_t GetPlayersAtStart() const;
	/** A level starts or restarts: listens when two players were asked for and the mode is Solo. */
	void OnLevelStart();
	/** Frees a secondary slot; with none left the mode goes back to Solo. */
	void Unbind(std::size_t InSlot);
	/** Back to Solo: every secondary slot is freed. */
	void SetSolo();

	/** A pad came or went: a lost pad's slot waits for it, and the same pad (by identity) gets its slot back. */
	void OnDeviceChanged(const DeviceChange& InChange);
	/**
	 * The slot of a button press: the main slot outside gameplay and in Solo, the device's slot in Local gameplay.
	 * A bound secondary device is ignored outside gameplay.
	 * IgnoredPress: nobody gets it (an unbound device in Local, a secondary player while listening);
	 * ConsumedPress: it joined, cancelled or opened a slot.
	 */
	int RoutePress(const InputButton& InButton, bool bInGameplay);
	/** A release: letting a held join key go gives the join up. */
	void RouteRelease(const InputButton& InButton);
	/** Advances a held join key; true when it just joined, with the button that was held. */
	bool Tick(float InDelta, InputButton& OutButton);
	/** Outside gameplay a free pad's Start asks to join; the menu takes the question once and confirms or drops it. */
	bool TakeMenuOffer(DeviceId& OutDevice);
	/** The confirmed join of an offering device: the main player keeps the device used before it. */
	bool ConfirmJoin(DeviceId InDevice);
	/** After a join made in a menu: the main seat is free again until the first press in the level. */
	void ReleaseMainSeat();
	/** A connected pad that is neither bound nor the main player's: it could join with Start. */
	bool HasSparePad() const;
	bool IsSlotSuspended(std::size_t InSlot) const { return Slots.IsSuspended(InSlot); }

private:
	FPersistentString IdentityOf(DeviceId InDevice) const;
	int RouteJoinPress(DeviceId InDevice, const InputButton& InButton);
	bool CanJoinDuringPlay(DeviceId InDevice, const InputButton& InButton) const;
	bool TryJoinDuringPlay(DeviceId InDevice);
	/** Gives the next free slot to the device; false when none is free. */
	bool Join(DeviceId InDevice);
	void StartJoinListening(bool bInDeferMain);
	static bool IsKeyboardDevice(DeviceId InDevice);
	bool IsSecondaryDevice(DeviceId InDevice) const;
	bool IsMainUsed(DeviceId InDevice) const;
	DeviceId MainDeviceForJoin() const;
	void Free(std::size_t InSlot);
	void Emit(std::size_t InSlot, DeviceId InDevice, SlotEvent InEvent) const;

	struct KnownDevice
	{
		DeviceId Id{ 0 };
		FPersistentString Identity;
	};

	PlayerSlotMap Slots;
	TArray<KnownDevice> Known;
	SlotSink Sink;
	PlayMode Mode{ PlayMode::Solo };
	bool bJoining{ false };
	DeviceId LastDevice{ KeyboardWasdDevice };
	/** The devices the main player has played with, and the one used last (0 until the first gameplay press). */
	TArray<DeviceId> MainUsed;
	DeviceId MainDevice{ 0 };
	bool bJoinDuringPlay{ true };
	/** The free pad that pressed Start in a menu (0: none), and the device that was in use before it. */
	DeviceId OfferDevice{ 0 };
	DeviceId OfferMain{ 0 };
	/** Pads that were unplugged; their ids are never reused. */
	TArray<DeviceId> Gone;
	/** The join key being held by the free keyboard half (device 0: none). */
	DeviceId HeldDevice{ 0 };
	InputButton HeldButton;
	float HeldTime{ 0.0f };
	/** Listening started before the main device was known: the first press takes slot 0. */
	bool bMainPending{ false };
	std::size_t PlayersAtStart{ 1 };
};
} // namespace game::model
