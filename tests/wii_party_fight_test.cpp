// Host-side test for the party's melee targeting and world removal rules
// (REVC-62).  No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_party_fight_test.cpp -o party_fight_test
//   ./party_fight_test
//
// CPed::FightStrike and CPed::CollideWithPed compared m_pedInObjective with
// FindPlayerPed() -- player 1 -- so an NPC whose objective was a partner was
// allowed to hit any near ped and was not dropped from the partner's melee
// list.  CWorld::RemoveEntityInsteadOfProcessingIt only protected player 1's
// ped from deletion, and CStreaming only protected the surface player 1 stood
// on.  These checks pin the party rules, their boundaries and the stock
// single-player answers.

#include "PartyFight.h"
#include "PartyWorld.h"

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
	// --- PartyFightObjectiveMatch: NPC/nil objectives keep stock meaning ---
	caseName = "fight objective non-player";
	Check(PartyFightObjectiveMatches(-1, -1), "no objective accepts any candidate");
	Check(PartyFightObjectiveMatches(-1, 0), "no objective accepts player 1");
	Check(PartyFightObjectiveMatches(-1, 1), "no objective accepts partner 2");
	Check(PartyFightObjectiveMatches(-1, 3), "no objective accepts partner 4");
	Check(PartyFightObjectiveMatches(4, 1), "out-of-range objective is treated as non-player");
	Check(PartyFightObjectiveMatches(99, 0), "large objective slot keeps stock meaning");

	// --- PartyFightObjectiveMatch: a player objective only matches itself --
	caseName = "fight objective player 1";
	Check(!PartyFightObjectiveMatches(0, -1), "player 1 objective rejects an NPC");
	Check(PartyFightObjectiveMatches(0, 0), "player 1 objective matches player 1");
	Check(!PartyFightObjectiveMatches(0, 1), "player 1 objective rejects partner 2");
	Check(!PartyFightObjectiveMatches(0, 2), "player 1 objective rejects partner 3");
	Check(!PartyFightObjectiveMatches(0, 3), "player 1 objective rejects partner 4");

	caseName = "fight objective partner 2";
	Check(!PartyFightObjectiveMatches(1, -1), "partner 2 objective rejects an NPC");
	Check(!PartyFightObjectiveMatches(1, 0), "partner 2 objective rejects player 1");
	Check(PartyFightObjectiveMatches(1, 1), "partner 2 objective matches partner 2");
	Check(!PartyFightObjectiveMatches(1, 2), "partner 2 objective rejects partner 3");
	Check(!PartyFightObjectiveMatches(1, 3), "partner 2 objective rejects partner 4");

	caseName = "fight objective partners 3 and 4";
	Check(!PartyFightObjectiveMatches(2, 0), "partner 3 objective rejects player 1");
	Check(!PartyFightObjectiveMatches(2, 1), "partner 3 objective rejects partner 2");
	Check(PartyFightObjectiveMatches(2, 2), "partner 3 objective matches partner 3");
	Check(!PartyFightObjectiveMatches(2, 3), "partner 3 objective rejects partner 4");
	Check(!PartyFightObjectiveMatches(3, 0), "partner 4 objective rejects player 1");
	Check(!PartyFightObjectiveMatches(3, 2), "partner 4 objective rejects partner 3");
	Check(PartyFightObjectiveMatches(3, 3), "partner 4 objective matches partner 4");

	// --- PartyFightSamePlayerTarget: melee-list cleanup compares two targets -
	caseName = "fight same player target";
	Check(!PartyFightSamePlayerTarget(-1, -1), "non-player objective is not a player target");
	Check(!PartyFightSamePlayerTarget(-1, 0), "non-player objective does not match player 1");
	Check(PartyFightSamePlayerTarget(0, 0), "player 1 matches player 1");
	Check(!PartyFightSamePlayerTarget(0, 1), "player 1 does not match partner 2");
	Check(PartyFightSamePlayerTarget(1, 1), "partner 2 matches partner 2");
	Check(!PartyFightSamePlayerTarget(1, 0), "partner 2 does not match player 1");
	Check(PartyFightSamePlayerTarget(2, 2), "partner 3 matches partner 3");
	Check(PartyFightSamePlayerTarget(3, 3), "partner 4 matches partner 4");
	Check(!PartyFightSamePlayerTarget(4, 4), "out-of-range slots do not match");

	// --- PartyWorldPedIsKept: every player slot is detached, not deleted ----
	caseName = "world ped removal";
	Check(!PartyWorldPedIsKept(-1), "a non-player ped is not kept by slot");
	Check(PartyWorldPedIsKept(0), "player 1's ped is kept");
	Check(PartyWorldPedIsKept(1), "partner 2's ped is kept");
	Check(PartyWorldPedIsKept(2), "partner 3's ped is kept");
	Check(PartyWorldPedIsKept(3), "partner 4's ped is kept");
	Check(!PartyWorldPedIsKept(4), "slot 4 is out of range");

	// --- PartyWorldAnyPlayerOnSurface: streaming protects any player's floor -
	caseName = "world surface protection";
	Check(!PartyWorldAnyPlayerOnSurface(nullptr, 4), "null surface flags");
	{
		bool none[4] = { false, false, false, false };
		Check(!PartyWorldAnyPlayerOnSurface(none, 4), "nobody stands on it");
		Check(!PartyWorldAnyPlayerOnSurface(none, 0), "zero count");
	}
	{
		bool player1[4] = { true, false, false, false };
		Check(PartyWorldAnyPlayerOnSurface(player1, 4), "player 1 stands on it");
	}
	{
		bool partner2[4] = { false, true, false, false };
		Check(PartyWorldAnyPlayerOnSurface(partner2, 4), "partner 2 stands on it");
	}
	{
		bool partner3[4] = { false, false, true, false };
		Check(PartyWorldAnyPlayerOnSurface(partner3, 4), "partner 3 stands on it");
	}
	{
		bool partner4[4] = { false, false, false, true };
		Check(PartyWorldAnyPlayerOnSurface(partner4, 4), "partner 4 stands on it");
	}
	{
		bool fifthOnly[5] = { false, false, false, false, true };
		Check(!PartyWorldAnyPlayerOnSurface(fifthOnly, 5),
			"count clamps to the four player slots");
	}

	if (failures != 0) {
		std::printf("party fight tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("party fight tests: all passed\n");
	return 0;
}
