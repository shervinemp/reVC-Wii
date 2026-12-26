// Host-side test for the garage's party rules (REVC-52).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_garage_party_test.cpp -o garage_party_test
//   ./garage_party_test
//
// CGarage::IsPlayerOutsideGarage asked only about player 1's body/vehicle, so
// a partner's car inside the Pay'n'Spray read as "nobody is in the garage" as
// soon as player 1 was outside: GS_OPENEDCONTAINSCAR went straight back to
// GS_OPENED and restarted the respray over and over.  These checks pin the
// party rule down: every present player counts, a player in a vehicle counts
// as their vehicle, and single-player is unchanged.
//
// REVC-64 adds named failure messages (so a mutation audit can name the exact
// failing assertion) and checks the array guards: null arrays and out-of-range
// counts must be handled like every sibling rule, not read out of bounds.

#include "GarageParty.h"

#include <climits>
#include <cstdio>

static int failures;

static void
Check(bool ok, const char *what)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		failures++;
	}
}

static GaragePlayerPlace
OnFoot(bool outside)
{
	GaragePlayerPlace p;
	p.inVehicle = false;
	p.vehicleOutside = true;
	p.vehicleInside = false;
	p.pedOutside = outside;
	p.pedInside = !outside;
	return p;
}

static GaragePlayerPlace
InCar(bool outside)
{
	GaragePlayerPlace p;
	p.inVehicle = true;
	p.vehicleOutside = outside;
	p.vehicleInside = !outside;
	p.pedOutside = true;
	p.pedInside = false;
	return p;
}

int
main()
{
	// --- single player is the stock test --------------------------------
	{
		GaragePlayerPlace p = OnFoot(true);
		Check(GaragePlayerOutside(p), "single on foot outside");
		Check(GaragePartyOutside(&p, 1) == true, "party of one on foot outside");
		Check(GaragePartyInside(&p, 1) == false, "party of one on foot not inside");
	}
	{
		GaragePlayerPlace p = InCar(false);
		Check(!GaragePlayerOutside(p), "single in car inside is not outside");
		Check(GaragePartyOutside(&p, 1) == false, "party of one in car inside");
		Check(GaragePartyInside(&p, 1) == true, "party of one in car inside is inside");
	}

	// --- player 1 outside, partner's car inside ------------------------
	// This is the Pay'n'Spray / bomb shop case that used to loop: player 1
	// on foot outside must not count as "the party is outside" while player
	// 2's car is in the garage.
	{
		GaragePlayerPlace places[2] = { OnFoot(true), InCar(false) };
		Check(GaragePartyOutside(places, 2) == false, "player 1 outside, partner car inside");
		Check(GaragePartyInside(places, 2) == false, "player 1 outside, partner car inside is not all inside");
	}

	// --- player 1 in their car inside, partner outside -----------------
	{
		GaragePlayerPlace places[2] = { InCar(false), OnFoot(true) };
		Check(GaragePartyOutside(places, 2) == false, "player 1 in car inside, partner outside");
	}

	// --- partner on foot inside keeps the party in ---------------------
	{
		GaragePlayerPlace places[2] = { OnFoot(true), OnFoot(false) };
		Check(GaragePartyOutside(places, 2) == false, "partner on foot inside");
	}

	// --- everybody outside is outside ----------------------------------
	{
		GaragePlayerPlace places[4] = { OnFoot(true), InCar(true), OnFoot(true), InCar(true) };
		Check(GaragePartyOutside(places, 4) == true, "all four outside (mixed)");
	}
	{
		GaragePlayerPlace places[4] = { InCar(true), OnFoot(true), OnFoot(true), InCar(true) };
		Check(GaragePartyOutside(places, 4) == true, "all four outside (mixed, slot 1 first)");
	}

	// --- one of four inside keeps the party in -------------------------
	{
		GaragePlayerPlace places[4] = { OnFoot(true), InCar(true), InCar(false), OnFoot(true) };
		Check(GaragePartyOutside(places, 4) == false, "one of four inside keeps party in");
	}

	// --- every player entirely inside ----------------------------------
	{
		GaragePlayerPlace places[4] = { InCar(false), InCar(false), OnFoot(false), InCar(false) };
		Check(GaragePartyInside(places, 4) == true, "all four inside");
		Check(GaragePartyOutside(places, 4) == false, "all four inside is not outside");
	}
	{
		GaragePlayerPlace places[4] = { InCar(false), InCar(true), InCar(false), InCar(false) };
		Check(GaragePartyInside(places, 4) == false, "one of four outside is not all inside");
	}

	// --- nobody present is not "everybody inside"; outside is vacuous --
	Check(GaragePartyOutside(nullptr, 0) == true, "outside with no players is vacuous");
	Check(GaragePartyInside(nullptr, 0) == false, "inside with no players is false");
	Check(GaragePartyOutside(nullptr, 4) == true, "null array with count is vacuously outside");
	Check(GaragePartyInside(nullptr, 4) == false, "null array with count is not inside");
	Check(GaragePartyOutside(nullptr, INT_MAX) == true, "null array with INT_MAX is vacuously outside");
	Check(GaragePartyInside(nullptr, INT_MAX) == false, "null array with INT_MAX is not inside");

	// --- count bounds: negative and above four -------------------------
	{
		GaragePlayerPlace places[4] = { OnFoot(true), OnFoot(true), OnFoot(true), OnFoot(true) };
		Check(GaragePartyOutside(places, -1) == true, "negative count is vacuously outside");
		Check(GaragePartyInside(places, -1) == false, "negative count is not inside");
		Check(GaragePartyOutside(places, INT_MIN) == true, "INT_MIN count is vacuously outside");
		Check(GaragePartyInside(places, INT_MIN) == false, "INT_MIN count is not inside");
		Check(GaragePartyOutside(places, INT_MAX) == true, "INT_MAX count clamps to four (outside)");
		Check(GaragePartyInside(places, INT_MAX) == false, "INT_MAX count clamps to four (outside)");
	}
	{
		GaragePlayerPlace places[4] = { InCar(false), InCar(false), InCar(false), InCar(false) };
		Check(GaragePartyInside(places, INT_MAX) == true, "INT_MAX count clamps to four (inside)");
	}
	{
		// An interior entry beyond slot 4 must not be read.
		GaragePlayerPlace places[5] = {
			OnFoot(true), OnFoot(true), OnFoot(true), OnFoot(true), InCar(false)
		};
		Check(GaragePartyOutside(places, 5) == true, "outside count clamps to four");
		Check(GaragePartyInside(places, 5) == false, "inside count clamps to four (fifth inside ignored)");
	}
	{
		GaragePlayerPlace places[5] = {
			InCar(false), InCar(false), InCar(false), InCar(false), OnFoot(true)
		};
		Check(GaragePartyInside(places, 5) == true, "inside count clamps to four (fifth outside ignored)");
	}
	{
		GaragePlayerPlace places[5] = {
			InCar(false), InCar(true), InCar(false), InCar(false), InCar(false)
		};
		Check(GaragePartyOutside(places, 5) == false, "outside count clamps to four (slot 2 inside)");
	}

	// --- the vehicle is what counts when a player is in one ------------
	{
		GaragePlayerPlace p;
		p.inVehicle = true;
		p.vehicleOutside = true;
		p.vehicleInside = false;
		p.pedOutside = false;
		p.pedInside = true;
		Check(GaragePlayerOutside(p), "in vehicle uses vehicleOutside, not pedOutside");
		Check(!GaragePlayerInside(p), "in vehicle uses vehicleInside, not pedInside");
	}

	// --- centring excepts the working car/driver, not player 1's --------
	{
		int workingCar = 1, playerCar = 2;
		Check(GarageCentreException(workingCar, playerCar) == workingCar,
			"working car beats player 1's car");
		int workingPed = 3, playerPed = 4;
		Check(GarageCentreException(workingPed, playerPed) == workingPed,
			"working ped beats player 1's ped");
		// No working entity: fall back to player 1's.
		Check(GarageCentreException(0, playerCar) == playerCar,
			"no working car falls back to player 1's car");
		Check(GarageCentreException(0, playerPed) == playerPed,
			"no working ped falls back to player 1's ped");
		// Working and player-1 entity are the same: still that one.
		Check(GarageCentreException(playerCar, playerCar) == playerCar,
			"same working and player car");
	}

	// --- the garage freezes the working driver's pad --------------------
	{
		Check(GarageFrozenPadSlot(0) == 0, "driver slot 0 freezes pad 0");
		Check(GarageFrozenPadSlot(1) == 2, "driver slot 1 freezes pad 2");
		Check(GarageFrozenPadSlot(2) == 3, "driver slot 2 freezes pad 3");
		Check(GarageFrozenPadSlot(3) == 4, "driver slot 3 freezes pad 4");
		Check(GarageFrozenPadSlot(-1) == 0, "negative driver slot falls back to pad 0");
		Check(GarageFrozenPadSlot(4) == 0, "driver slot 4 falls back to pad 0");
		Check(GarageFrozenPadSlot(INT_MIN) == 0, "INT_MIN driver slot falls back to pad 0");
		Check(GarageFrozenPadSlot(INT_MAX) == 0, "INT_MAX driver slot falls back to pad 0");
	}

	// --- the respray garage clears the right fire timer while closing (REVC-75)
	{
		Check(GarageFireTimerOwnerFor(true, false) == GARAGE_FIRE_TIMER_CAR,
			"burning car clears the car fire timer");
		Check(GarageFireTimerOwnerFor(false, true) == GARAGE_FIRE_TIMER_BIKE,
			"burning bike clears the bike fire timer");
		Check(GarageFireTimerOwnerFor(false, false) == GARAGE_FIRE_TIMER_NONE,
			"non-car non-bike clears no fire timer");
		Check(GarageFireTimerOwnerFor(true, true) == GARAGE_FIRE_TIMER_CAR,
			"car wins if both vehicle flags are set");
		// REVC-76: exhaustive truth table, so a dropped/negated/ swapped
		// branch cannot survive unnoticed.
		static const GarageFireTimerOwner expected[2][2] = {
			{ GARAGE_FIRE_TIMER_NONE, GARAGE_FIRE_TIMER_BIKE },
			{ GARAGE_FIRE_TIMER_CAR,  GARAGE_FIRE_TIMER_CAR }
		};
		bool tableOk = true;
		for(int car = 0; car < 2; car++)
			for(int bike = 0; bike < 2; bike++)
				if(GarageFireTimerOwnerFor(car != 0, bike != 0) != expected[car][bike])
					tableOk = false;
		Check(tableOk, "fire timer owner truth table for every car/bike flag pair");
	}

	// --- a stored car or bike keeps its bomb across store/restore (REVC-77)
	{
		Check(GarageStoredCarKeepsBomb(true, false) == true,
			"stored car keeps its bomb");
		Check(GarageStoredCarKeepsBomb(false, true) == true,
			"stored bike keeps its bomb");
		Check(GarageStoredCarKeepsBomb(false, false) == false,
			"stored non-car non-bike has no bomb to keep");
		Check(GarageStoredCarKeepsBomb(true, true) == true,
			"stored vehicle with both flags keeps its bomb");
		// Exhaustive truth table, so a dropped or negated bike branch cannot
		// survive unnoticed.
		static const bool expectedBomb[2][2] = {
			{ false, true },
			{ true,  true }
		};
		bool bombTableOk = true;
		for(int car = 0; car < 2; car++)
			for(int bike = 0; bike < 2; bike++)
				if(GarageStoredCarKeepsBomb(car != 0, bike != 0) != expectedBomb[car][bike])
					bombTableOk = false;
		Check(bombTableOk, "stored bomb truth table for every car/bike flag pair");
	}

	// --- a stored bomb keeps its rigger slot in the flags field (REVC-78)
	{
		Check(GarageStoredCarRiggerCode(true, 0) == 1, "rigger code: player 1 is 1");
		Check(GarageStoredCarRiggerCode(true, 1) == 2, "rigger code: player 2 is 2");
		Check(GarageStoredCarRiggerCode(true, 2) == 3, "rigger code: player 3 is 3");
		Check(GarageStoredCarRiggerCode(true, 3) == 4, "rigger code: player 4 is 4");
		Check(GarageStoredCarRiggerCode(false, 1) == 0, "rigger code: non-player has no code");
		Check(GarageStoredCarRiggerCode(true, -1) == 0, "rigger code: slot -1 has no code");
		Check(GarageStoredCarRiggerCode(true, 4) == 0, "rigger code: slot 4 is outside the party");
		Check(GarageStoredCarRiggerCode(true, INT_MIN) == 0, "rigger code: INT_MIN has no code");
		Check(GarageStoredCarRiggerCode(true, INT_MAX) == 0, "rigger code: INT_MAX has no code");

		Check(GarageStoredCarRiggerSlot(0) == -1, "rigger slot: code 0 is no rigger");
		Check(GarageStoredCarRiggerSlot(1 << GARAGE_STORED_CAR_RIGGER_SHIFT) == 0,
		      "rigger slot: code 1 is player 1");
		Check(GarageStoredCarRiggerSlot(2 << GARAGE_STORED_CAR_RIGGER_SHIFT) == 1,
		      "rigger slot: code 2 is player 2");
		Check(GarageStoredCarRiggerSlot(3 << GARAGE_STORED_CAR_RIGGER_SHIFT) == 2,
		      "rigger slot: code 3 is player 3");
		Check(GarageStoredCarRiggerSlot(4 << GARAGE_STORED_CAR_RIGGER_SHIFT) == 3,
		      "rigger slot: code 4 is player 4");
		Check(GarageStoredCarRiggerSlot(5 << GARAGE_STORED_CAR_RIGGER_SHIFT) == -1,
		      "rigger slot: code 5 is invalid");
		Check(GarageStoredCarRiggerSlot(7 << GARAGE_STORED_CAR_RIGGER_SHIFT) == -1,
		      "rigger slot: code 7 is invalid");
		Check(GarageStoredCarRiggerSlot(0xF) == -1,
		      "rigger slot: proof flags alone decode as no rigger");
		Check(GarageStoredCarRiggerSlot((3 << GARAGE_STORED_CAR_RIGGER_SHIFT) | 0x1F) == 2,
		      "rigger slot: the five proof flags do not disturb the rigger code");
		Check(GarageStoredCarRiggerSlot((2 << GARAGE_STORED_CAR_RIGGER_SHIFT) | (1 << 11)) == 1,
		      "rigger slot: bits above the rigger field are ignored");
		Check(GarageStoredCarRiggerSlot((int)(0x80000000u | (4u << GARAGE_STORED_CAR_RIGGER_SHIFT))) == 3,
		      "rigger slot: the sign bit does not affect decoding");
		// Round-trip each player slot through the code and back.
		bool roundTripOk = true;
		for(int slot = 0; slot < 4; slot++){
			const int code = GarageStoredCarRiggerCode(true, slot);
			if(GarageStoredCarRiggerSlot(code << GARAGE_STORED_CAR_RIGGER_SHIFT) != slot)
				roundTripOk = false;
		}
		Check(roundTripOk, "rigger slot: every player slot round-trips through the code");
	}

	// --- a stored timed-active bomb keeps its fuse countdown (REVC-79)
	{
		Check(GarageStoredCarBombTimerCode(false, 7000) == 0,
		      "bomb timer code: non timed-active bomb stores no countdown");
		Check(GarageStoredCarBombTimerCode(false, 1) == 0,
		      "bomb timer code: non timed-active bomb with positive timer stores nothing");
		Check(GarageStoredCarBombTimerCode(true, 0) == 0,
		      "bomb timer code: a zero timer stores no countdown");
		Check(GarageStoredCarBombTimerCode(true, -1) == 0,
		      "bomb timer code: a negative timer stores no countdown");
		Check(GarageStoredCarBombTimerCode(true, INT_MIN) == 0,
		      "bomb timer code: INT_MIN stores no countdown");
		Check(GarageStoredCarBombTimerCode(true, 1) == 1,
		      "bomb timer code: 1 ms is preserved");
		Check(GarageStoredCarBombTimerCode(true, 3047) == 3047,
		      "bomb timer code: an explosion fuse of 3047 ms is preserved");
		Check(GarageStoredCarBombTimerCode(true, 7000) == 7000,
		      "bomb timer code: the armed 7000 ms timer is preserved");
		Check(GarageStoredCarBombTimerCode(true, GARAGE_STORED_CAR_BOMB_TIMER_MAX) ==
		      GARAGE_STORED_CAR_BOMB_TIMER_MAX,
		      "bomb timer code: the largest field value is preserved");
		Check(GarageStoredCarBombTimerCode(true, GARAGE_STORED_CAR_BOMB_TIMER_MAX + 1) ==
		      GARAGE_STORED_CAR_BOMB_TIMER_MAX,
		      "bomb timer code: a timer above the field clamps to the maximum");
		Check(GarageStoredCarBombTimerCode(true, INT_MAX) == GARAGE_STORED_CAR_BOMB_TIMER_MAX,
		      "bomb timer code: INT_MAX clamps to the maximum");

		Check(GarageStoredCarBombTimer(0) == 0,
		      "bomb timer: no flags decode as no countdown");
		Check(GarageStoredCarBombTimer(1 << GARAGE_STORED_CAR_BOMB_TIMER_SHIFT) == 1,
		      "bomb timer: the low bit decodes as 1 ms");
		Check(GarageStoredCarBombTimer(7000 << GARAGE_STORED_CAR_BOMB_TIMER_SHIFT) == 7000,
		      "bomb timer: 7000 ms round-trips");
		Check(GarageStoredCarBombTimer(GARAGE_STORED_CAR_BOMB_TIMER_MAX <<
		                               GARAGE_STORED_CAR_BOMB_TIMER_SHIFT) ==
		      GARAGE_STORED_CAR_BOMB_TIMER_MAX,
		      "bomb timer: every field bit decodes");
		Check(GarageStoredCarBombTimer((5 << GARAGE_STORED_CAR_BOMB_TIMER_SHIFT)) == 5,
		      "bomb timer: an arbitrary value decodes");
		Check(GarageStoredCarBombTimer(0x1F) == 0,
		      "bomb timer: proof flags alone decode as no countdown");
		Check(GarageStoredCarBombTimer((4 << GARAGE_STORED_CAR_RIGGER_SHIFT) | 0x1F) == 0,
		      "bomb timer: the rigger code alone decodes as no countdown");
		Check(GarageStoredCarBombTimer((3 << GARAGE_STORED_CAR_RIGGER_SHIFT) | 0x1F |
		                               (7000 << GARAGE_STORED_CAR_BOMB_TIMER_SHIFT)) == 7000,
		      "bomb timer: proof and rigger bits do not disturb the countdown");
		Check(GarageStoredCarBombTimer((int)(0x80000000u |
		                                     (1234u << GARAGE_STORED_CAR_BOMB_TIMER_SHIFT))) == 1234,
		      "bomb timer: the sign bit does not affect decoding");
		Check(GarageStoredCarBombTimer(1 << (GARAGE_STORED_CAR_BOMB_TIMER_SHIFT + 13)) == 0,
		      "bomb timer: bits above the timer field are ignored");
		Check(((GARAGE_STORED_CAR_RIGGER_MASK << GARAGE_STORED_CAR_RIGGER_SHIFT) &
		       (GARAGE_STORED_CAR_BOMB_TIMER_MASK << GARAGE_STORED_CAR_BOMB_TIMER_SHIFT)) == 0,
		      "bomb timer: the timer field does not overlap the rigger slot");
		Check((0x1F & (GARAGE_STORED_CAR_BOMB_TIMER_MASK << GARAGE_STORED_CAR_BOMB_TIMER_SHIFT)) == 0,
		      "bomb timer: the timer field does not overlap the proof flags");
		Check(GarageStoredCarRiggerSlot(7000 << GARAGE_STORED_CAR_BOMB_TIMER_SHIFT) == -1,
		      "bomb timer: timer bits alone decode as no rigger");

		// Combined flags: proof flags, rigger slot and timer all at once.
		static const int timers[] = { 1, 500, 3047, 7000, GARAGE_STORED_CAR_BOMB_TIMER_MAX };
		bool comboOk = true;
		for(int slot = 0; slot < 4; slot++){
			for(int t = 0; t < 5; t++){
				const int code = GarageStoredCarRiggerCode(true, slot);
				const int tcode = GarageStoredCarBombTimerCode(true, timers[t]);
				const int flags = 0x1F | (code << GARAGE_STORED_CAR_RIGGER_SHIFT) |
				                  (tcode << GARAGE_STORED_CAR_BOMB_TIMER_SHIFT);
				if(GarageStoredCarRiggerSlot(flags) != slot ||
				   GarageStoredCarBombTimer(flags) != timers[t] ||
				   (flags & 0x1F) != 0x1F)
					comboOk = false;
			}
		}
		Check(comboOk, "bomb timer: proof flags, rigger slot and countdown all round-trip together");
	}

	if(failures != 0){
		std::printf("garage party tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("garage party tests: all passed\n");
	return 0;
}
