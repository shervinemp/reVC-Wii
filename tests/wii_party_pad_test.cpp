// Host-side test for the party's pad lookups (REVC-53).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_party_pad_test.cpp -o party_pad_test
//   ./party_pad_test
//
// The REVC-52 IsPlayer() audit found car-entry and combat callbacks that
// asked player 1's pad even when the ped they were handling was a partner:
// PedAnimDoorOpenCB (seat player's controls-disabled), PedAnimGetInCB (quick
// jump-in accelerate/brake), KillCharOnFootArmed/Melee and PedFight
// (target player's controls-disabled), plus the leave-car/enter-car checks
// and per-player state.  These checks pin down that each callback reads the
// pad that belongs to the player it is handling.

#include "PartyPad.h"

#include <cstdio>

struct TestPad
{
	int accelerate;
	int brake;
	bool controlsDisabled;
};

static int failures;
static const char *caseName;

static void
Check(bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", caseName);
		failures++;
	}
}

int
main()
{
	// Pad slots: player 1 is pad 0; players 2..4 are PAD_COOP..PAD_COOP3
	// (2..4).  Pad 1 is the debug pad and belongs to no player.
	caseName = "pad slot of player 1 is 0";
	Check(PartyPadSlot(0) == 0);
	caseName = "pad slot of player 2 is PAD_COOP (2)";
	Check(PartyPadSlot(1) == 2);
	caseName = "pad slot of player 3 is PAD_COOP2 (3)";
	Check(PartyPadSlot(2) == 3);
	caseName = "pad slot of player 4 is PAD_COOP3 (4)";
	Check(PartyPadSlot(3) == 4);
	caseName = "no pad slot for non-player -1";
	Check(PartyPadSlot(-1) == -1);
	caseName = "no pad slot for slot 4";
	Check(PartyPadSlot(4) == -1);

	// What each pad is holding in this scenario: player 2 holds accelerate,
	// player 3 holds brake, player 4 has controls disabled, player 1 is idle
	// and enabled.
	TestPad pads[5] = {
		{ 0, 0, false },	// pad 0: player 1
		{ 0, 0, false },	// pad 1: debug pad
		{ 255, 0, false },	// pad 2: player 2
		{ 0, 255, false },	// pad 3: player 3
		{ 0, 0, true },	// pad 4: player 4
	};
	TestPad *p1 = &pads[PartyPadSlot(0)];
	TestPad *p2 = &pads[PartyPadSlot(1)];
	TestPad *p3 = &pads[PartyPadSlot(2)];
	TestPad *p4 = &pads[PartyPadSlot(3)];

	// A second scenario: only player 1 is holding accelerate and has controls
	// disabled.  None of that may leak onto a partner.
	TestPad player1Only[5] = {
		{ 255, 0, true },	// pad 0: player 1
		{ 0, 0, false },
		{ 0, 0, false },	// pad 2: partner 2 idle
		{ 0, 0, false },	// pad 3: partner 3 idle
		{ 0, 0, false },	// pad 4: partner 4 idle
	};
	TestPad *altP2 = &player1Only[PartyPadSlot(1)];

	// PedAnimDoorOpenCB: the abort reads the seated player's controls.
	caseName = "door open: dead ped aborts";
	Check(PartyDoorOpenAborts(true, false, false) == true);
	caseName = "door open: player 1 disabled does not abort partner entry into empty seat";
	Check(PartyDoorOpenAborts(false, false, true) == false);
	caseName = "door open: partner 4 disabled in the seat aborts";
	Check(PartyDoorOpenAborts(false, true, p4->controlsDisabled) == true);
	caseName = "door open: partner 2 enabled in the seat does not abort";
	Check(PartyDoorOpenAborts(false, true, p2->controlsDisabled) == false);

	// PedAnimGetInCB quick jump-in reads the entering player's own pedals.
	caseName = "quick jump-in: partner 2 accelerate on own pad triggers";
	Check(PartyQuickJumpIn(true, true, p2->accelerate, p2->brake, true, true) == true);
	caseName = "quick jump-in: partner 3 brake on own pad triggers";
	Check(PartyQuickJumpIn(true, true, p3->accelerate, p3->brake, true, true) == true);
	caseName = "quick jump-in: player 1 accelerate does not trigger partner 2";
	Check(PartyQuickJumpIn(true, true, altP2->accelerate, altP2->brake, true, true) == false);
	caseName = "quick jump-in: partner 4 disabled pad reads no pedals";
	Check(PartyQuickJumpIn(true, true, p4->accelerate, p4->brake, true, true) == false);
	caseName = "quick jump-in: non-player never triggers";
	Check(PartyQuickJumpIn(false, true, 255, 255, true, true) == false);
	caseName = "quick jump-in: right door does not trigger";
	Check(PartyQuickJumpIn(true, false, 255, 255, true, true) == false);
	caseName = "quick jump-in: occupied driver seat does not trigger";
	Check(PartyQuickJumpIn(true, true, 255, 255, true, false) == false);
	caseName = "quick jump-in: non-car does not trigger";
	Check(PartyQuickJumpIn(true, true, 255, 255, false, true) == false);

	// Combat callbacks: the target player's own controls-disabled state.
	caseName = "target controls-disabled: partner 4 disabled is seen";
	Check(PartyTargetControlsDisabled(true, p4->controlsDisabled) == true);
	caseName = "target controls-disabled: player 1 disabled does not affect partner 2";
	Check(PartyTargetControlsDisabled(true, altP2->controlsDisabled) == false);
	caseName = "target controls-disabled: player 1 disabled is seen";
	Check(PartyTargetControlsDisabled(true, true) == true);
	caseName = "target controls-disabled: non-player is false";
	Check(PartyTargetControlsDisabled(false, true) == false);

	// OBJECTIVE_LEAVE_CAR waits for the player's own accelerate.
	caseName = "leave car: partner 2 holding accelerate waits";
	Check(PartyLeaveCarCanExit(true, p2->accelerate, false) == false);
	caseName = "leave car: partner 3 without accelerate exits";
	Check(PartyLeaveCarCanExit(true, p3->accelerate, false) == true);
	caseName = "leave car: player 1 holding accelerate waits";
	Check(PartyLeaveCarCanExit(true, 255, false) == false);
	caseName = "leave car: player 1 disabled pad has no accelerate, exits";
	Check(PartyLeaveCarCanExit(true, p1->accelerate, false) == true);
	caseName = "leave car: NPC exits regardless";
	Check(PartyLeaveCarCanExit(false, 255, false) == true);
	caseName = "leave car: bus jacked exits regardless";
	Check(PartyLeaveCarCanExit(true, 255, true) == true);

	// OBJECTIVE_ENTER_CAR at range: the player's own controls-disabled.
	caseName = "enter car restore: partner 4 disabled waits";
	Check(PartyEnterCarCanRestore(true, p4->controlsDisabled) == false);
	caseName = "enter car restore: partner 2 enabled restores";
	Check(PartyEnterCarCanRestore(true, p2->controlsDisabled) == true);
	caseName = "enter car restore: player 1 disabled waits";
	Check(PartyEnterCarCanRestore(true, true) == false);
	caseName = "enter car restore: NPC restores";
	Check(PartyEnterCarCanRestore(false, true) == true);

	// Per-player info (bump-car timer, bus fare): acting player first, then a
	// player in the vehicle, else player 1.
	caseName = "player info slot: acting player uses own slot";
	Check(PartyPlayerInfoSlot(1, -1) == 1);
	caseName = "player info slot: NPC uses player in vehicle";
	Check(PartyPlayerInfoSlot(-1, 2) == 2);
	caseName = "player info slot: NPC with no player in vehicle falls back to player 1";
	Check(PartyPlayerInfoSlot(-1, -1) == 0);
	caseName = "player info slot: acting player beats vehicle occupant";
	Check(PartyPlayerInfoSlot(3, 1) == 3);

	// First matching player slot (bus fare player, car-in-objective checks).
	bool matches[4] = { false, false, true, false };
	caseName = "first player slot: finds partner 2 in slot 2";
	Check(PartyFirstPlayerSlot(matches, 4) == 2);
	bool none[4] = { false, false, false, false };
	caseName = "first player slot: none present is -1";
	Check(PartyFirstPlayerSlot(none, 4) == -1);
	caseName = "first player slot: null is -1";
	Check(PartyFirstPlayerSlot(0, 0) == -1);

	if (failures != 0) {
		std::printf("party pad tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("party pad tests: all passed\n");
	return 0;
}
