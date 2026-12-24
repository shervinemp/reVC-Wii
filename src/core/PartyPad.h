#ifndef __GTA_PARTYPAD_H__
#define __GTA_PARTYPAD_H__

// The party and the pads (REVC-53).
//
// Player 1 reads pad 0 (PAD1).  The partners do NOT read pads 1..3: pad 1 is
// the engine's debug pad (PAD2), so the Wii port gives the partners their own
// slots, PAD_COOP..PAD_COOP3 (2..4).  CPad::GetPadFromPlayer() in
// PlayerPed.cpp is the engine's lookup; this header names the same mapping and
// the small decisions the car-entry and combat callbacks make, so the host
// test (tests/wii_party_pad_test.cpp) checks them without the engine.
//
// The REVC-52 audit found a handful of callbacks that still read player 1's
// pad for whichever player they were handling: the door-open abort and the
// quick jump-in in PedAI.cpp, the controls-disabled combat waits in PedAI.cpp
// and PedFight.cpp, and the leave-car/enter-car pad checks.

// CWorld::Players slots are 0..3 (shown in the game as player 1..4).
// Returns the pad slot for that player, or -1 when the slot is not a player.
// Mirrors GetPadIndexFromPlayer() in src/peds/PlayerPed.cpp: player 1 is pad
// 0, partners are PAD_COOP + (slot - 1) (2..4), pad 1 is never a player's.
inline int
PartyPadSlot(int playerSlot)
{
	if (playerSlot < 0 || playerSlot >= 4)
		return -1;
	if (playerSlot == 0)
		return 0;
	return 2 + (playerSlot - 1);
}

// PedAnimDoorOpenCB: the entering ped quits if it is dead, or if the player
// already sitting in the seat has their controls disabled (garage respray,
// cutscene).  The disabled state must be the seated player's own.
inline bool
PartyDoorOpenAborts(bool pedDead, bool seatIsPlayer, bool seatControlsDisabled)
{
	return pedDead || (seatIsPlayer && seatControlsDisabled);
}

// PedAnimGetInCB quick jump-in: the left-front door of a car with no driver,
// and the entering player holding accelerate or brake flat on their own pad.
// GetAccelerate()/GetBrake() return 0..255.
inline bool
PartyQuickJumpIn(bool isPlayer, bool frontLeftDoor,
                   int accelerate, int brake,
                   bool isCar, bool driverSeatEmpty)
{
	if (!isPlayer || !frontLeftDoor || !isCar || !driverSeatEmpty)
		return false;
	return accelerate >= 255 || brake >= 255;
}

// KillCharOnFootArmed / KillCharOnFootMelee / PedFight: a combat callback
// watches a player target while that target's controls are disabled; it must
// read the target player's own pad.
inline bool
PartyTargetControlsDisabled(bool targetIsPlayer, bool targetControlsDisabled)
{
	return targetIsPlayer && targetControlsDisabled;
}

// OBJECTIVE_LEAVE_CAR: a player only leaves when their own accelerate is up
// (or the bus has been jacked).  A non-player is never held.
inline bool
PartyLeaveCarCanExit(bool isPlayer, int accelerate, bool busJacked)
{
	return !isPlayer || accelerate == 0 || busJacked;
}

// OBJECTIVE_ENTER_CAR at range: a player with controls disabled waits instead
// of dropping the objective.  A non-player is unchanged.
inline bool
PartyEnterCarCanRestore(bool isPlayer, bool controlsDisabled)
{
	return !isPlayer || !controlsDisabled;
}

// Per-player state (the bump-car timer, the bus fare counter) belongs to the
// player involved: the acting player ped if there is one, else a player found
// in the vehicle, else player 1 (slot 0), which is the stock answer.
inline int
PartyPlayerInfoSlot(int selfSlot, int vehicleSlot)
{
	if (selfSlot >= 0 && selfSlot < 4)
		return selfSlot;
	if (vehicleSlot >= 0 && vehicleSlot < 4)
		return vehicleSlot;
	return 0;
}

// The first matching player slot, or -1.  matches is indexed by
// CWorld::Players slot; count is clamped to 0..4.
inline int
PartyFirstPlayerSlot(const bool *matches, int count)
{
	if (matches == 0)
		return -1;
	if (count > 4)
		count = 4;
	for (int i = 0; i < count; i++) {
		if (matches[i])
			return i;
	}
	return -1;
}

#endif
