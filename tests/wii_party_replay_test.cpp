// Host-side test for replaying a recorded partner (REVC-62).  No Wii
// toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_party_replay_test.cpp -o party_replay_test
//   ./party_replay_test
//
// CReplay records every ped type but only created a CPlayerPed for
// PEDTYPE_PLAYER1; a recorded partner typed PLAYER2..4 was recreated as a
// CCivilianPed (without CPlayerPed's members) while IsPlayer() still answered
// true for it.  These checks pin the player ped-type test.

#include "PartyReplay.h"

#include <climits>
#include <cstdio>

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

int
main()
{
	// PEDTYPE_PLAYER1 = 0, PLAYER2 = 1, PLAYER3 = 2, PLAYER4 = 3,
	// CIVMALE = 4, CIVFEMALE = 5 (src/peds/PedType.h).
	caseName = "replay player ped types";
	Check(PartyReplayPedTypeIsPlayer(0), "PLAYER1 is a player ped type");
	Check(PartyReplayPedTypeIsPlayer(1), "PLAYER2 is a player ped type");
	Check(PartyReplayPedTypeIsPlayer(2), "PLAYER3 is a player ped type");
	Check(PartyReplayPedTypeIsPlayer(3), "PLAYER4 is a player ped type");

	caseName = "replay non-player ped types";
	Check(!PartyReplayPedTypeIsPlayer(-1), "negative ped type is not a player");
	Check(!PartyReplayPedTypeIsPlayer(4), "CIVMALE is not a player ped type");
	Check(!PartyReplayPedTypeIsPlayer(5), "CIVFEMALE is not a player ped type");
	Check(!PartyReplayPedTypeIsPlayer(6), "COP is not a player ped type");
	Check(!PartyReplayPedTypeIsPlayer(99), "large ped type is not a player");
	Check(!PartyReplayPedTypeIsPlayer(INT_MIN), "INT_MIN ped type is not a player");
	Check(!PartyReplayPedTypeIsPlayer(INT_MAX), "INT_MAX ped type is not a player");

	if (failures != 0) {
		std::printf("party replay tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("party replay tests: all passed\n");
	return 0;
}
