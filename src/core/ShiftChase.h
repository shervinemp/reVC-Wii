#ifndef __GTA_SHIFTCHASE_H__
#define __GTA_SHIFTCHASE_H__

// Cop shift chase helpers (REVC-49).
//
// Kept as plain functions in their own header so the host test in
// tests/wii_shift_chase_test.cpp checks the same rules the mode and the
// scripted seek use.

// The takedown's two numbers, matching kStopRange and kStopSpeed in
// CoopModes.cpp: a suspect within 12 m of a player that is moving slower
// than 5 m/s (game speed 0.1, 1.0 being 50 m/s) for 1.2 s is caught.
const float kShiftTakedownRange = 12.0f;
const float kShiftTakedownSpeed = 0.1f;
// The cruiser counts as in front of the suspect once it is this many metres
// ahead of it along the suspect's heading (centre to centre; a car is about
// 4.5 m long).  At 0 (level already counts) the cruiser braked alongside the
// suspect and lost it: 0 of 17 runs caught the first case.  At 1 m it stays
// on the throttle until it is really ahead, then brakes in front of it.
const float kShiftInFront = 1.0f;
// Approach geometry, in the suspect's own frame:
//  - the suspect flees directly away from the crew, so a cruiser aimed at its
//    centre just tailgates its rear bumper at the suspect's own speed;
//  - while behind it (ahead < kShiftInFront) inside kShiftAlongsideRange,
//    aim kShiftAlongsideOffset metres to its right, to pull alongside;
//  - once level with or ahead of it, aim straight at it, to cut across its
//    nose and then brake in front.
const float kShiftAlongsideRange = 45.0f;
const float kShiftAlongsideOffset = 4.0f;
// Beyond this distance the scripted seek prefers the car path network to the
// suspect: a straight line across a block puts the cruiser against a wall
// while the suspect drives round it.
const float kShiftPathRange = 45.0f;
// While following the path network, keep the cruiser to 30 m/s (0.6): full
// throttle round road corners tipped the cruiser over (run path1: upz=-1.00,
// wheels=0, then "player 1 down").
const float kShiftPathSpeed = 0.6f;

// Where the scripted seek aims for the cop shift's case, in the suspect's
// own frame: `aimAhead` metres along its forward vector and `aimRight`
// metres to its right, from the suspect's position.
inline void ShiftCaseAimOffset(float distance, float ahead, float &aimAhead, float &aimRight)
{
	aimAhead = 0.0f;
	if(distance <= kShiftAlongsideRange && ahead < kShiftInFront)
		aimRight = kShiftAlongsideOffset;
	else
		aimRight = 0.0f;
}

// The scripted seek's speed cap for the cop shift's case chase.
//  - Outside the takedown range: full throttle (or the path speed while
//    following the road network), to close on a suspect fleeing at about
//    0.42 (21 m/s).
//  - Inside the range and the suspect is slow enough for the takedown clock
//    (kStopSpeed): brake (0) so the cruiser stays inside the 12 m circle for
//    the 1.2 s hold instead of overshooting it.
//  - Inside the range, suspect still fast, cruiser in front of it: brake (0)
//    and block its path, so its own flee AI runs into the stopped cruiser.
//  - Inside the range, suspect still fast, cruiser alongside or behind: full
//    throttle to get in front of it.
inline float ShiftCaseSeekSpeedCap(float distance, float suspectSpeed, float ahead,
                                    bool followingPath = false)
{
	if(distance > kShiftTakedownRange)
		return followingPath ? kShiftPathSpeed : 1.0f;
	if(suspectSpeed < kShiftTakedownSpeed)
		return 0.0f;
	if(ahead > kShiftInFront)
		return 0.0f;
	return 1.0f;
}

// Whether the scripted seek should prefer the car path network to the
// suspect (far away) rather than aim straight at it.
inline bool ShiftCaseUsePath(float distance)
{
	return distance > kShiftPathRange;
}

#endif
