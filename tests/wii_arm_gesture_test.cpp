// Host-side test for the minigames' held arming gestures (REVC-54).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_arm_gesture_test.cpp -o arm_gesture_test
//   ./arm_gesture_test
//
// A held driving button (the derby's horn, the football's brake) must only arm
// when the press began while the party was already stopped and gathered.  A
// brake pressed while driving and kept down at a red light is the same press
// and must not arm once the car stops; releasing and pressing again while
// stopped can.

#include "ArmGesture.h"

#include <cstdio>

static int failures;

static void
Check(bool ok, const char *name)
{
	if(!ok){
		std::printf("FAIL: %s\n", name);
		failures++;
	}
}

int
main()
{
	// --- eligibility is every condition together ---------------------------
	Check(ArmHoldEligible(true, true, false, false, true, true, true, true),
	      "eligible: on, paired, no mode, not wanted, out of cooldown, in car, parked, gathered");
	Check(!ArmHoldEligible(false, true, false, false, true, true, true, true),
	      "eligible: minigames switch off");
	Check(!ArmHoldEligible(true, false, false, false, true, true, true, true),
	      "eligible: nobody paired");
	Check(!ArmHoldEligible(true, true, true, false, true, true, true, true),
	      "eligible: a mode is already active");
	Check(!ArmHoldEligible(true, true, false, true, true, true, true, true),
	      "eligible: party wanted");
	Check(!ArmHoldEligible(true, true, false, false, false, true, true, true),
	      "eligible: still in the rearm cooldown");
	Check(!ArmHoldEligible(true, true, false, false, true, false, true, true),
	      "eligible: on foot, not in a car");
	Check(!ArmHoldEligible(true, true, false, false, true, true, false, true),
	      "eligible: car still moving");
	Check(!ArmHoldEligible(true, true, false, false, true, true, true, false),
	      "eligible: party not gathered");

	// --- tap gestures need a settled party too ------------------------------
	Check(ArmTapEligible(true, true, false, false, true, true, true, true),
	      "tap eligible: on, paired, no mode, not wanted, out of cooldown, on foot, at rest, gathered");
	Check(!ArmTapEligible(false, true, false, false, true, true, true, true),
	      "tap eligible: minigames switch off");
	Check(!ArmTapEligible(true, false, false, false, true, true, true, true),
	      "tap eligible: nobody paired");
	Check(!ArmTapEligible(true, true, true, false, true, true, true, true),
	      "tap eligible: a mode is already active");
	Check(!ArmTapEligible(true, true, false, true, true, true, true, true),
	      "tap eligible: party wanted");
	Check(!ArmTapEligible(true, true, false, false, false, true, true, true),
	      "tap eligible: still in the rearm cooldown");
	Check(!ArmTapEligible(true, true, false, false, true, false, true, true),
	      "tap eligible: in a vehicle");
	Check(!ArmTapEligible(true, true, false, false, true, true, false, true),
	      "tap eligible: running");
	Check(!ArmTapEligible(true, true, false, false, true, true, true, false),
	      "tap eligible: party not gathered");

	// --- the hold state machine -------------------------------------------
	{
		unsigned int since = 0;
		bool spent = false;
		Check(ArmGestureHoldStep(false, true, 1000, since, spent, 600) == ARM_HOLD_IDLE,
		      "hold: not pressed is idle");
		Check(ArmGestureHoldStep(true, true, 1000, since, spent, 600) == ARM_HOLD_PENDING,
		      "hold: a fresh valid press starts the clock");
		Check(since == 1000, "hold: the clock starts at the press");
		Check(ArmGestureHoldStep(true, true, 1599, since, spent, 600) == ARM_HOLD_PENDING,
		      "hold: one millisecond short does not arm");
		Check(ArmGestureHoldStep(true, true, 1600, since, spent, 600) == ARM_HOLD_ARMED,
		      "hold: 600 ms on the horn arms");
		Check(ArmGestureHoldStep(true, true, 1601, since, spent, 600) == ARM_HOLD_SPENT,
	      "hold: the same press arms once");
		Check(ArmGestureHoldStep(false, true, 1602, since, spent, 600) == ARM_HOLD_IDLE,
		"hold: release clears the spent latch");
		Check(!spent && since == 0, "hold: release resets the clock and latch");
	}

	// --- a press that began while ineligible is spent until released --------
	{
		unsigned int since = 0;
		bool spent = false;
		// Braking to a stop: brake down while moving (ineligible) at 1000.
		Check(ArmGestureHoldStep(true, false, 1000, since, spent, 1000) == ARM_HOLD_SPENT,
		      "traffic: brake pressed while moving is spent at once");
		// Stopped at 1200, same press still down.
		Check(ArmGestureHoldStep(true, true, 1200, since, spent, 1000) == ARM_HOLD_SPENT,
		      "traffic: the same brake press does not become valid when the car stops");
		// More than a second after the press, still held at the light.
		Check(ArmGestureHoldStep(true, true, 2500, since, spent, 1000) == ARM_HOLD_SPENT,
		      "traffic: a brake held at a red light does not arm the football");
		// Release and press again while stopped: now a deliberate hold.
		Check(ArmGestureHoldStep(false, true, 2600, since, spent, 1000) == ARM_HOLD_IDLE,
		      "traffic: releasing resets");
		Check(ArmGestureHoldStep(true, true, 2700, since, spent, 1000) == ARM_HOLD_PENDING,
		      "traffic: a fresh press while stopped starts the hold");
		Check(ArmGestureHoldStep(true, true, 3699, since, spent, 1000) == ARM_HOLD_PENDING,
		      "traffic: 999 ms while stopped does not arm");
		Check(ArmGestureHoldStep(true, true, 3700, since, spent, 1000) == ARM_HOLD_ARMED,
		      "traffic: 1000 ms while stopped arms the football");
	}

	// --- losing eligibility mid-hold spends the press ----------------------
	{
		unsigned int since = 0;
		bool spent = false;
		Check(ArmGestureHoldStep(true, true, 5000, since, spent, 600) == ARM_HOLD_PENDING,
		      "mid-hold: valid press starts");
		Check(ArmGestureHoldStep(true, false, 5200, since, spent, 600) == ARM_HOLD_SPENT,
		      "mid-hold: car moving again spends the press");
		Check(ArmGestureHoldStep(true, true, 6000, since, spent, 600) == ARM_HOLD_SPENT,
		      "mid-hold: re-stopping while still holding does not arm");
	}

	// --- both lengths used by the modes ------------------------------------
	{
		unsigned int since = 0;
		bool spent = false;
		Check(ArmGestureHoldStep(true, true, 1000, since, spent, 600) == ARM_HOLD_PENDING,
		      "derby: 600 ms hold starts");
		Check(ArmGestureHoldStep(true, true, 1599, since, spent, 600) == ARM_HOLD_PENDING,
		      "derby: 599 ms is not enough");
		Check(ArmGestureHoldStep(true, true, 1600, since, spent, 600) == ARM_HOLD_ARMED,
		      "derby: 600 ms arms");
	}
	{
		unsigned int since = 0;
		bool spent = false;
		Check(ArmGestureHoldStep(true, true, 2000, since, spent, 1000) == ARM_HOLD_PENDING,
		      "pitch: 1000 ms hold starts");
		Check(ArmGestureHoldStep(true, true, 2999, since, spent, 1000) == ARM_HOLD_PENDING,
		      "pitch: 999 ms is not enough");
		Check(ArmGestureHoldStep(true, true, 3000, since, spent, 1000) == ARM_HOLD_ARMED,
		      "pitch: 1000 ms arms");
	}

	if(failures != 0){
		std::printf("arm gesture tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("arm gesture tests: all passed\n");
	return 0;
}
