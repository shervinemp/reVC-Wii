// Host-side test for the party's ped AI and garage rules (REVC-61).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_party_ped_test.cpp -o party_ped_test
//   ./party_ped_test
//
// Two places in the ped code still asked FindPlayerPed() -- player 1 -- to
// decide whether a leader or an attacker was a human, so a partner leading or
// attacking a pedestrian was treated like an NPC.  The garage's
// PedInCarToWorkOff also chose the first player in the working car rather
// than its driver, and CarAtTheDoor always chose player 1's car even when a
// partner's car was the one at the door.  These checks pin down the party
// rules, their boundaries and their single-player fallbacks.

#include "PartyPed.h"
#include "GarageParty.h"

#include <climits>
#include <cstdio>
#include <limits>

static int failures;
static const char *caseName;

static void
Check(bool ok, const char *what)
{
	if (!ok) {
		std::printf("FAIL: %s: %s\n", caseName, what);
		failures++;
	}
}

static GaragePartyDriver
Driver(bool present, bool inVehicle, bool isDriver)
{
	GaragePartyDriver d;
	d.present = present;
	d.inVehicle = inVehicle;
	d.isDriver = isDriver;
	return d;
}

static GaragePartyVehicle
Vehicle(bool present, bool inVehicle, float distanceSq)
{
	GaragePartyVehicle v;
	v.present = present;
	v.inVehicle = inVehicle;
	v.distanceSq = distanceSq;
	return v;
}

static GaragePartyMember
Member(bool present, bool inVehicle, float distanceSq)
{
	GaragePartyMember m;
	m.present = present;
	m.inVehicle = inVehicle;
	m.distanceSq = distanceSq;
	return m;
}

int
main()
{
	// --- PartyLeaderIsPlayer: slots 0..3 are the four players --------
	caseName = "leader slot range";
	Check(PartyLeaderIsPlayer(0), "slot 0 is player 1");
	Check(PartyLeaderIsPlayer(1), "slot 1 is player 2");
	Check(PartyLeaderIsPlayer(2), "slot 2 is player 3");
	Check(PartyLeaderIsPlayer(3), "slot 3 is player 4");
	Check(!PartyLeaderIsPlayer(-1), "no leader is not a player");
	Check(!PartyLeaderIsPlayer(-100), "negative slot is not a player");
	Check(!PartyLeaderIsPlayer(4), "slot 4 is out of range");
	Check(!PartyLeaderIsPlayer(99), "large slot is out of range");
	Check(!PartyLeaderIsPlayer(INT_MIN), "INT_MIN slot is not a player");
	Check(!PartyLeaderIsPlayer(INT_MAX), "INT_MAX slot is not a player");

	// --- PartyThreatIgnored: mission friend / gang7 / leader ---------
	caseName = "threat from partner ped";
	Check(PartyThreatIgnored(true, true, false, 1, true, false),
		"mission friend ignores a partner's attack");
	Check(PartyThreatIgnored(false, true, true, 1, true, false),
		"gang7 ignores a partner's attack");
	Check(PartyThreatIgnored(true, true, false, 1, false, false),
		"mission friend ignores a partner's vehicle attack");
	Check(PartyThreatIgnored(true, true, true, 2, true, false),
		"mission friend gang7 ignores player 3's attack");

	caseName = "threat non-player";
	Check(!PartyThreatIgnored(true, true, false, -1, false, false),
		"mission friend does not ignore an NPC");
	Check(!PartyThreatIgnored(false, true, false, 0, true, false),
		"non-mission ped does not ignore a player");
	Check(!PartyThreatIgnored(true, false, false, 1, true, false),
		"non-friend mission char does not ignore a partner");
	Check(!PartyThreatIgnored(false, false, true, -1, false, false),
		"gang7 does not ignore an NPC ped");
	Check(!PartyThreatIgnored(false, false, true, 1, false, false),
		"gang7's vehicle exception is unchanged (ped only)");
	Check(!PartyThreatIgnored(false, false, false, 1, true, false),
		"nobody special is ignored for an ordinary ped");
	Check(!PartyThreatIgnored(false, false, false, 0, true, false),
		"ordinary ped still ignores no player 1 attack");
	Check(!PartyThreatIgnored(false, false, false, 3, true, false),
		"ordinary ped still ignores no player 4 attack");
	Check(PartyThreatIgnored(true, true, false, 3, true, false),
		"mission friend ignores player 4's ped attack");
	Check(PartyThreatIgnored(true, true, false, 0, false, false),
		"mission friend ignores player 1's vehicle attack");
	Check(!PartyThreatIgnored(true, true, false, 4, true, false),
		"out-of-range attacker slot is not a player");
	Check(!PartyThreatIgnored(true, true, false, -2, true, false),
		"negative attacker slot is not a player");
	Check(!PartyThreatIgnored(true, true, false, INT_MIN, true, false),
		"INT_MIN attacker slot is not a player");
	Check(!PartyThreatIgnored(true, true, false, INT_MAX, true, false),
		"INT_MAX attacker slot is not a player");
	Check(!PartyThreatIgnored(false, false, true, INT_MIN, true, false),
		"gang7 does not ignore an INT_MIN attacker slot");
	Check(!PartyThreatIgnored(false, false, true, INT_MAX, true, false),
		"gang7 does not ignore an INT_MAX attacker slot");

	caseName = "threat from leader";
	Check(PartyThreatIgnored(false, false, false, -1, false, true),
		"an attacker who is the leader is ignored");
	Check(PartyThreatIgnored(true, true, false, -1, false, true),
		"leader wins over the other flags");
	Check(!PartyThreatIgnored(false, false, false, -1, false, false),
		"no leader, no exemption");

	// --- GarageWorkingPlayerSlot: driver first, then first rider ------
	caseName = "garage working player";
	Check(GarageWorkingPlayerSlot(nullptr, 4) == -1, "null drivers");
	Check(GarageWorkingPlayerSlot(nullptr, 0) == -1, "zero count");
	{
		GaragePartyDriver d[1] = { Driver(true, true, true) };
		Check(GarageWorkingPlayerSlot(d, 1) == 0, "player 1 driving alone");
		Check(GarageWorkingPlayerSlot(d, 0) == -1, "count 0 ignores the array");
	}
	{
		GaragePartyDriver d[2] = {
			Driver(false, false, false),
			Driver(true, true, true),
		};
		Check(GarageWorkingPlayerSlot(d, 2) == 1, "partner 2 driving, player 1 absent");
	}
	{
		// The REVC-61 defect: player 1 rides shotgun while partner 2 drives.
		// The old PedInCarToWorkOn returned slot 0 (first in the car).
		GaragePartyDriver d[2] = {
			Driver(true, true, false),
			Driver(true, true, true),
		};
		Check(GarageWorkingPlayerSlot(d, 2) == 1,
			"partner 2 driving with player 1 passenger picks the driver");
	}
	{
		GaragePartyDriver d[2] = {
			Driver(true, true, true),
			Driver(true, true, false),
		};
		Check(GarageWorkingPlayerSlot(d, 2) == 0,
			"player 1 driving with partner 2 passenger picks player 1");
	}
	{
		GaragePartyDriver d[4] = {
			Driver(true, true, false),
			Driver(false, false, false),
			Driver(true, true, true),
			Driver(true, true, false),
		};
		Check(GarageWorkingPlayerSlot(d, 4) == 2,
			"player 3 driving with player 1 and player 4 passengers");
	}
	{
		GaragePartyDriver d[3] = {
			Driver(true, true, false),
			Driver(true, false, false),
			Driver(true, true, false),
		};
		Check(GarageWorkingPlayerSlot(d, 3) == 0,
			"no player driver falls back to the first present rider");
	}
	{
		GaragePartyDriver d[3] = {
			Driver(true, false, false),
			Driver(true, false, false),
			Driver(true, true, false),
		};
		Check(GarageWorkingPlayerSlot(d, 3) == 2,
			"present players outside the car are skipped");
	}
	{
		GaragePartyDriver d[2] = {
			Driver(true, false, true),
			Driver(true, false, false),
		};
		Check(GarageWorkingPlayerSlot(d, 2) == -1,
			"isDriver without inVehicle is not accepted");
	}
	{
		GaragePartyDriver d[3] = {
			Driver(true, false, false),
			Driver(false, false, false),
			Driver(true, false, false),
		};
		Check(GarageWorkingPlayerSlot(d, 3) == -1,
			"nobody in the working car");
	}
	{
		GaragePartyDriver d[5] = {
			Driver(false, false, false),
			Driver(false, false, false),
			Driver(false, false, false),
			Driver(false, false, false),
			Driver(true, true, true),
		};
		Check(GarageWorkingPlayerSlot(d, 5) == -1,
			"count clamps to the four player slots");
	}
	{
		GaragePartyDriver d[2] = {
			Driver(true, true, true),
			Driver(true, true, true),
		};
		Check(GarageWorkingPlayerSlot(d, 2) == 0,
			"two drivers in one car resolves to the lower slot");
	}
	{
		GaragePartyDriver d[4] = {
			Driver(false, false, false),
			Driver(true, true, true),
			Driver(false, false, false),
			Driver(false, false, false),
		};
		Check(GarageWorkingPlayerSlot(d, INT_MAX) == 1,
			"INT_MAX count clamps to the four player slots");
		Check(GarageWorkingPlayerSlot(d, INT_MIN) == -1,
			"INT_MIN count has no players");
		Check(GarageWorkingPlayerSlot(d, -1) == -1,
			"negative count has no players");
	}

	// --- GarageNearestVehicleSlot: nearest party vehicle, not player 1 --
	caseName = "garage nearest vehicle";
	Check(GarageNearestVehicleSlot(nullptr, 4) == -1, "null vehicles");
	Check(GarageNearestVehicleSlot(nullptr, 0) == -1, "zero count");
	{
		GaragePartyVehicle v[3] = {
			Vehicle(true, true, 100.0f),
			Vehicle(true, true, 4.0f),
			Vehicle(true, true, 9.0f),
		};
		Check(GarageNearestVehicleSlot(v, 3) == 1,
			"partner 2's nearer car beats player 1's far car");
	}
	{
		// The collector's door defect: player 1 is driving elsewhere, the
		// partner is the one at the door.
		GaragePartyVehicle v[2] = {
			Vehicle(true, true, 2500.0f),
			Vehicle(true, true, 2.0f),
		};
		Check(GarageNearestVehicleSlot(v, 2) == 1,
			"partner at the door wins over player 1 across the map");
	}
	{
		GaragePartyVehicle v[3] = {
			Vehicle(false, true, 0.0f),
			Vehicle(true, false, 0.0f),
			Vehicle(true, true, 16.0f),
		};
		Check(GarageNearestVehicleSlot(v, 3) == 2,
			"absent and on-foot players are skipped");
	}
	{
		GaragePartyVehicle v[3] = {
			Vehicle(true, true, 4.0f),
			Vehicle(true, true, 4.0f),
			Vehicle(true, true, 1.0f),
		};
		Check(GarageNearestVehicleSlot(v, 3) == 2,
			"strictly nearer slot wins over an equal-distance lower slot");
	}
	{
		GaragePartyVehicle v[3] = {
			Vehicle(true, true, 4.0f),
			Vehicle(true, true, 4.0f),
			Vehicle(true, true, 4.0f),
		};
		Check(GarageNearestVehicleSlot(v, 3) == 0,
			"equal distances keep the lower slot");
	}
	{
		GaragePartyVehicle v[3] = {
			Vehicle(true, true, -1.0f),
			Vehicle(true, true, 25.0f),
			Vehicle(true, true, 0.0f),
		};
		Check(GarageNearestVehicleSlot(v, 3) == 2,
			"negative distance is ignored, zero distance is valid");
	}
	{
		GaragePartyVehicle v[2] = {
			Vehicle(true, false, 0.0f),
			Vehicle(true, false, 0.0f),
		};
		Check(GarageNearestVehicleSlot(v, 2) == -1,
			"nobody in a vehicle");
	}
	{
		GaragePartyVehicle v[5] = {
			Vehicle(false, false, 0.0f),
			Vehicle(false, false, 0.0f),
			Vehicle(false, false, 0.0f),
			Vehicle(false, false, 0.0f),
			Vehicle(true, true, 0.0f),
		};
		Check(GarageNearestVehicleSlot(v, 5) == -1,
			"count clamps to the four player slots");
	}
	{
		GaragePartyVehicle v[3] = {
			Vehicle(true, true, std::numeric_limits<float>::quiet_NaN()),
			Vehicle(true, true, 25.0f),
			Vehicle(true, true, 4.0f),
		};
		Check(GarageNearestVehicleSlot(v, 3) == 2,
			"NaN distance is ignored rather than winning");
	}
	{
		GaragePartyVehicle v[4] = {
			Vehicle(true, true, 9.0f),
			Vehicle(false, true, 0.0f),
			Vehicle(false, true, 0.0f),
			Vehicle(false, true, 0.0f),
		};
		Check(GarageNearestVehicleSlot(v, INT_MAX) == 0,
			"INT_MAX count clamps to the four player slots");
		Check(GarageNearestVehicleSlot(v, INT_MIN) == -1,
			"INT_MIN count finds no vehicle");
		Check(GarageNearestVehicleSlot(v, -1) == -1,
			"negative count finds no vehicle");
	}

	// --- GaragePartyWithin: on-foot vs in-car radius, inclusive --------
	caseName = "garage party within";
	Check(!GaragePartyWithin(nullptr, 4, 100.0f, 400.0f), "null members");
	Check(!GaragePartyWithin(nullptr, 0, 100.0f, 400.0f), "zero count");
	{
		GaragePartyMember onFoot[1] = { Member(true, false, 100.0f) };
		Check(GaragePartyWithin(onFoot, 1, 100.0f, 0.0f),
			"on-foot radius is inclusive at the boundary");
		Check(!GaragePartyWithin(onFoot, 1, 99.9f, 1000.0f),
			"just outside the on-foot boundary is not rescued by the in-car radius");
	}
	{
		GaragePartyMember car[1] = { Member(true, true, 225.0f) };
		Check(GaragePartyWithin(car, 1, 0.0f, 225.0f),
			"in-car radius is inclusive at the boundary");
		Check(!GaragePartyWithin(car, 1, 1000.0f, 224.9f),
			"just outside the in-car boundary is not rescued by the on-foot radius");
	}
	{
		GaragePartyMember m[1] = { Member(true, true, 225.0f) };
		Check(!GaragePartyWithin(m, 1, 400.0f, 100.0f),
			"in a vehicle uses the in-car radius, not the on-foot one");
		Check(GaragePartyWithin(m, 1, 1.0f, 225.0f),
			"in a vehicle uses the in-car radius");
	}
	{
		GaragePartyMember m[1] = { Member(true, false, 225.0f) };
		Check(!GaragePartyWithin(m, 1, 100.0f, 400.0f),
			"on foot uses the on-foot radius, not the in-car one");
		Check(GaragePartyWithin(m, 1, 225.0f, 1.0f),
			"on foot uses the on-foot radius");
	}
	{
		GaragePartyMember m[2] = {
			Member(false, false, 0.0f),
			Member(true, true, 50.0f),
		};
		Check(GaragePartyWithin(m, 2, 1.0f, 100.0f),
			"player 1 absent, partner 2 near");
	}
	{
		GaragePartyMember m[2] = {
			Member(true, true, 0.0f),
			Member(false, true, 0.0f),
		};
		Check(!GaragePartyWithin(m, 2, -1.0f, -1.0f),
			"negative radii match nobody");
		Check(!GaragePartyWithin(m, 2, -100.0f, -1.0f),
			"negative on-foot radius does not match");
		Check(GaragePartyWithin(m, 2, 0.0f, 0.0f),
			"zero radius matches zero distance");
	}
	{
		GaragePartyMember m[2] = {
			Member(true, false, -1.0f),
			Member(true, true, 4.0f),
		};
		Check(!GaragePartyWithin(m, 2, 100.0f, 1.0f),
			"negative squared distance is ignored");
		Check(GaragePartyWithin(m, 2, 100.0f, 4.0f),
			"valid partner distance still matches");
	}
	{
		GaragePartyMember m[2] = {
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
		};
		Check(!GaragePartyWithin(m, 2, 100.0f, 400.0f),
			"nobody present matches nobody");
	}
	{
		GaragePartyMember m[5] = {
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
			Member(true, false, 0.0f),
		};
		Check(!GaragePartyWithin(m, 5, 100.0f, 400.0f),
			"count clamps to the four player slots");
	}
	{
		GaragePartyMember m[2] = {
			Member(true, false, std::numeric_limits<float>::quiet_NaN()),
			Member(true, false, 4.0f),
		};
		Check(!GaragePartyWithin(m, 2, 1.0f, 1.0f),
			"NaN distance is ignored");
		Check(GaragePartyWithin(m, 2, 4.0f, 1.0f),
			"valid partner distance still matches after NaN");
	}
	{
		GaragePartyMember onFoot[1] = { Member(true, false, 0.0f) };
		GaragePartyMember inCar[1] = { Member(true, true, 0.0f) };
		Check(!GaragePartyWithin(onFoot, 1, std::numeric_limits<float>::quiet_NaN(), 1.0f),
			"NaN radius matches nobody");
		Check(!GaragePartyWithin(inCar, 1, 1.0f, std::numeric_limits<float>::quiet_NaN()),
			"NaN in-car radius matches nobody");
		Check(GaragePartyWithin(inCar, 1, std::numeric_limits<float>::quiet_NaN(), 1.0f),
			"NaN on-foot radius does not affect an in-car member");
	}
	{
		GaragePartyMember m[4] = {
			Member(false, false, 0.0f),
			Member(true, false, 4.0f),
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
		};
		Check(GaragePartyWithin(m, INT_MAX, 4.0f, 4.0f),
			"INT_MAX count clamps to the four player slots");
		Check(!GaragePartyWithin(m, INT_MIN, 4.0f, 4.0f),
			"INT_MIN count matches nobody");
		Check(!GaragePartyWithin(m, -1, 4.0f, 4.0f),
			"negative count matches nobody");
	}

	// --- GaragePlayerClearsDoor / GaragePartyClearsDoor ---------------
	caseName = "garage door clearance";
	Check(GaragePlayerClearsDoor(true, false, false, true), "standing on the door");
	Check(GaragePlayerClearsDoor(false, true, false, true), "jumping");
	Check(GaragePlayerClearsDoor(false, false, true, true), "falling");
	Check(GaragePlayerClearsDoor(false, false, false, false), "not standing");
	Check(GaragePlayerClearsDoor(true, true, true, false), "all true");
	Check(!GaragePlayerClearsDoor(false, false, false, true),
		"standing beside the door needs no clearance");

	caseName = "garage party door clearance";
	Check(!GaragePartyClearsDoor(nullptr, 4), "null clearance array");
	{
		bool none[4] = { false, false, false, false };
		Check(!GaragePartyClearsDoor(none, 4), "nobody needs clearance");
		Check(!GaragePartyClearsDoor(none, 0), "zero count");
	}
	{
		bool partnerOnly[4] = { false, true, false, false };
		Check(GaragePartyClearsDoor(partnerOnly, 4),
			"partner 2 under the door clears it");
	}
	{
		bool player3Only[4] = { false, false, true, false };
		Check(GaragePartyClearsDoor(player3Only, 4),
			"player 3 under the door clears it");
	}
	{
		bool slot0AbsentPartner[4] = { false, true, false, false };
		Check(GaragePartyClearsDoor(slot0AbsentPartner, 4),
			"player 1 absent, partner 2 under the door clears it");
	}
	{
		bool fifthOnly[5] = { false, false, false, false, true };
		Check(!GaragePartyClearsDoor(fifthOnly, 5),
			"count clamps to the four player slots");
	}
	{
		bool partnerOnly[4] = { false, true, false, false };
		Check(GaragePartyClearsDoor(partnerOnly, INT_MAX),
			"INT_MAX count clamps to the four player slots");
		Check(!GaragePartyClearsDoor(partnerOnly, INT_MIN),
			"INT_MIN count needs no clearance");
		Check(!GaragePartyClearsDoor(partnerOnly, -1),
			"negative count needs no clearance");
	}

	if (failures != 0) {
		std::printf("party ped tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("party ped tests: all passed\n");
	return 0;
}
