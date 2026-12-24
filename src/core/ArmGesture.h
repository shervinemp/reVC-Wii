#ifndef __GTA_ARMGESTURE_H__
#define __GTA_ARMGESTURE_H__

// Held arming gestures for the minigames (REVC-54).
//
// The derby's horn, the football's brake, cops & robbers' nod and King of the
// Hill's aim are ordinary driving/aim buttons as well as gestures.  A hold
// makes a tap harmless, but a press that began while the party was driving,
// scattered or out of the mode's reach must not turn into an arm the moment the
// car stops at a light.  The press has to begin while the arming conditions
// already hold, stay eligible for the whole hold, and is spent until released.
// Kept as plain functions so tests/wii_arm_gesture_test.cpp checks the same
// state machine the modes use.

enum eArmHold
{
	ARM_HOLD_IDLE,		// button is not down
	ARM_HOLD_PENDING,	// button is down, held from a valid start, not long enough yet
	ARM_HOLD_ARMED,	// held long enough this frame; ask to arm
	ARM_HOLD_SPENT		// this press cannot arm; release before trying again
};

// Whether the conditions for starting a held gesture are met this frame.
inline bool
ArmHoldEligible(bool minigamesOn, bool pairActive, bool modeActive,
                 bool wanted, bool cooldownOver,
                 bool inVehicle, bool parked, bool gathered)
{
	return minigamesOn && pairActive && !modeActive && !wanted && cooldownOver &&
	       inVehicle && parked && gathered;
}

// Tap gestures (the toy race's jump, the dance-off's duck) cannot be held,
// so they are only read from a settled party: everybody on foot, at rest,
// gathered, not wanted, no mode active, out of the rearm cooldown.  A tap
// while running or in a car is dropped rather than remembered for the window.
inline bool
ArmTapEligible(bool minigamesOn, bool pairActive, bool modeActive, bool wanted,
                bool cooldownOver, bool onFoot, bool atRest, bool gathered)
{
	return minigamesOn && pairActive && !modeActive && !wanted && cooldownOver &&
	       onFoot && atRest && gathered;
}

// Advance one player's held-gesture state.
//   held     the button is down this frame
//   eligible ArmHoldEligible() this frame
//   now      milliseconds
//   since    when this press's valid hold began (0 = not yet)
//   spent    this press has already armed or was disqualified
//   holdMs   how long the valid hold has to last
inline eArmHold
ArmGestureHoldStep(bool held, bool eligible, unsigned int now,
                    unsigned int &since, bool &spent, unsigned int holdMs)
{
	if(!held){
		since = 0;
		spent = false;
		return ARM_HOLD_IDLE;
	}
	if(spent)
		return ARM_HOLD_SPENT;
	if(since == 0){
		if(!eligible){
			spent = true;
			return ARM_HOLD_SPENT;
		}
		since = now;
		return ARM_HOLD_PENDING;
	}
	if(!eligible){
		since = 0;
		spent = true;
		return ARM_HOLD_SPENT;
	}
	if(now - since >= holdMs){
		since = 0;
		spent = true;
		return ARM_HOLD_ARMED;
	}
	return ARM_HOLD_PENDING;
}

#endif
