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

#include "GarageParty.h"

#include <cstdio>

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
	int failures = 0;

	// --- single player is the stock test --------------------------------
	{
		GaragePlayerPlace p = OnFoot(true);
		if(!GaragePlayerOutside(p))
			failures++;
		if(GaragePartyOutside(&p, 1) != true)
			failures++;
		if(GaragePartyInside(&p, 1) != false)
			failures++;
	}
	{
		GaragePlayerPlace p = InCar(false);
		if(GaragePlayerOutside(p))
			failures++;
		if(GaragePartyOutside(&p, 1) != false)
			failures++;
		if(GaragePartyInside(&p, 1) != true)
			failures++;
	}

	// --- player 1 outside, partner's car inside ------------------------
	// This is the Pay'n'Spray / bomb shop case that used to loop: player 1
	// on foot outside must not count as "the party is outside" while player
	// 2's car is in the garage.
	{
		GaragePlayerPlace places[2] = { OnFoot(true), InCar(false) };
		if(GaragePartyOutside(places, 2) != false)
			failures++;
		if(GaragePartyInside(places, 2) != false)
			failures++;
	}

	// --- player 1 in their car inside, partner outside -----------------
	{
		GaragePlayerPlace places[2] = { InCar(false), OnFoot(true) };
		if(GaragePartyOutside(places, 2) != false)
			failures++;
	}

	// --- partner on foot inside keeps the party in ---------------------
	{
		GaragePlayerPlace places[2] = { OnFoot(true), OnFoot(false) };
		if(GaragePartyOutside(places, 2) != false)
			failures++;
	}

	// --- everybody outside is outside ----------------------------------
	{
		GaragePlayerPlace places[4] = { OnFoot(true), InCar(true), OnFoot(true), InCar(true) };
		if(GaragePartyOutside(places, 4) != true)
			failures++;
	}
	{
		GaragePlayerPlace places[4] = { InCar(true), OnFoot(true), OnFoot(true), InCar(true) };
		if(GaragePartyOutside(places, 4) != true)
			failures++;
	}

	// --- one of four inside keeps the party in -------------------------
	{
		GaragePlayerPlace places[4] = { OnFoot(true), InCar(true), InCar(false), OnFoot(true) };
		if(GaragePartyOutside(places, 4) != false)
			failures++;
	}

	// --- every player entirely inside ----------------------------------
	{
		GaragePlayerPlace places[4] = { InCar(false), InCar(false), OnFoot(false), InCar(false) };
		if(GaragePartyInside(places, 4) != true)
			failures++;
		if(GaragePartyOutside(places, 4) != false)
			failures++;
	}
	{
		GaragePlayerPlace places[4] = { InCar(false), InCar(true), InCar(false), InCar(false) };
		if(GaragePartyInside(places, 4) != false)
			failures++;
	}

	// --- nobody present is not "everybody inside"; outside is vacuous --
	if(GaragePartyOutside(nullptr, 0) != true)
		failures++;
	if(GaragePartyInside(nullptr, 0) != false)
		failures++;

	// --- the vehicle is what counts when a player is in one ------------
	{
		GaragePlayerPlace p;
		p.inVehicle = true;
		p.vehicleOutside = true;
		p.vehicleInside = false;
		p.pedOutside = false;
		p.pedInside = true;
		if(!GaragePlayerOutside(p))
			failures++;
		if(GaragePlayerInside(p))
			failures++;
	}

	// --- centring excepts the working car/driver, not player 1's --------
	{
		int workingCar = 1, playerCar = 2;
		if(GarageCentreException(workingCar, playerCar) != workingCar)
			failures++;
		int workingPed = 3, playerPed = 4;
		if(GarageCentreException(workingPed, playerPed) != workingPed)
			failures++;
		// No working entity: fall back to player 1's.
		if(GarageCentreException(0, playerCar) != playerCar)
			failures++;
		if(GarageCentreException(0, playerPed) != playerPed)
			failures++;
		// Working and player-1 entity are the same: still that one.
		if(GarageCentreException(playerCar, playerCar) != playerCar)
			failures++;
	}

	// --- the garage freezes the working driver's pad --------------------
	{
		if(GarageFrozenPadSlot(0) != 0)
			failures++;
		if(GarageFrozenPadSlot(1) != 2)
			failures++;
		if(GarageFrozenPadSlot(2) != 3)
			failures++;
		if(GarageFrozenPadSlot(3) != 4)
			failures++;
		if(GarageFrozenPadSlot(-1) != 0)
			failures++;
		if(GarageFrozenPadSlot(4) != 0)
			failures++;
	}

	if(failures != 0){
		std::printf("garage party tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("garage party tests: all passed\n");
	return 0;
}
