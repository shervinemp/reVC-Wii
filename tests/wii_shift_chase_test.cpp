// Host-side test for the cop shift chase helpers (REVC-49).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -I src/core tests/wii_shift_chase_test.cpp -o shift_chase_test
//   ./shift_chase_test
//
// The scripted cop shift chase is built around the takedown rule in
// CoopModes.cpp: a suspect within 12 m of a player that is moving slower
// than 5 m/s (game speed 0.1) for 1.2 s is caught.  These checks pin down
// the speed cap and aim rules the seek uses to get in front of the suspect:
//   * outside 12 m: full throttle (or the lower path speed while following
//     the road network);
//   * inside 12 m and the suspect is already slow: brake, to stay in range;
//   * inside 12 m and the suspect is still fast: brake when in front to block
//     it, full throttle otherwise to get in front;
//   * while behind the suspect inside 45 m: aim to its right so the cruiser
//     pulls alongside instead of tailgating its rear bumper.

#include "ShiftChase.h"

#include <cmath>
#include <cstdio>

static bool
Near(float a, float b, float eps = 1e-4f)
{
	return std::fabs(a - b) <= eps;
}

int
main()
{
	int failures = 0;

	// --- the takedown numbers ----------------------------------------------
	if(!Near(kShiftTakedownRange, 12.0f))
		failures++;
	if(!Near(kShiftTakedownSpeed, 0.1f))
		failures++;

	// --- speed cap ---------------------------------------------------------
	// Outside the takedown range: full throttle.
	if(!Near(ShiftCaseSeekSpeedCap(90.0f, 0.42f, 0.0f), 1.0f))
		failures++;
	if(!Near(ShiftCaseSeekSpeedCap(12.1f, 0.42f, 5.0f), 1.0f))
		failures++;
	// Inside 12 m and the suspect is below the takedown speed: brake.
	if(!Near(ShiftCaseSeekSpeedCap(6.0f, 0.09f, 0.0f), 0.0f))
		failures++;
	if(!Near(ShiftCaseSeekSpeedCap(11.9f, 0.0f, -3.0f), 0.0f))
		failures++;
	// Exactly at the threshold is not "slower than": it is still fast.
	if(Near(ShiftCaseSeekSpeedCap(6.0f, 0.1f, 0.0f), 0.0f))
		failures++;
	// Inside 12 m, suspect fast, cruiser ahead (> kShiftInFront): brake to
	// block it.
	if(kShiftInFront > 0.0f){
		if(!Near(ShiftCaseSeekSpeedCap(8.0f, 0.42f, kShiftInFront + 0.5f), 0.0f))
			failures++;
	}
	if(!Near(ShiftCaseSeekSpeedCap(8.0f, 0.42f, 2.0f), 0.0f))
		failures++;
	// Inside 12 m, suspect fast, cruiser behind or exactly level: full
	// throttle to get in front.
	if(!Near(ShiftCaseSeekSpeedCap(8.0f, 0.42f, kShiftInFront), 1.0f))
		failures++;
	if(!Near(ShiftCaseSeekSpeedCap(8.0f, 0.42f, -5.0f), 1.0f))
		failures++;
	// Following the path far away: the reduced path speed, not full throttle.
	if(!Near(ShiftCaseSeekSpeedCap(60.0f, 0.42f, 0.0f, true), kShiftPathSpeed))
		failures++;
	// Inside the takedown range the path speed no longer applies: brake rules
	// win.
	if(!Near(ShiftCaseSeekSpeedCap(8.0f, 0.42f, 2.0f, true), 0.0f))
		failures++;
	if(!Near(ShiftCaseSeekSpeedCap(8.0f, 0.42f, -5.0f, true), 1.0f))
		failures++;

	// --- path range --------------------------------------------------------
	if(ShiftCaseUsePath(20.0f))
		failures++;
	if(ShiftCaseUsePath(kShiftPathRange))
		failures++;
	if(!ShiftCaseUsePath(kShiftPathRange + 1.0f))
		failures++;

	// --- aim offset --------------------------------------------------------
	{
		float ahead, right;
		// Far away, straight at the suspect.
		ShiftCaseAimOffset(90.0f, 0.0f, ahead, right);
		if(!Near(ahead, 0.0f) || !Near(right, 0.0f))
			failures++;
		// Inside 45 m but behind: pull alongside to the suspect's right.
		ShiftCaseAimOffset(30.0f, -10.0f, ahead, right);
		if(!Near(ahead, 0.0f) || !Near(right, kShiftAlongsideOffset))
			failures++;
		ShiftCaseAimOffset(6.0f, -2.0f, ahead, right);
		if(!Near(ahead, 0.0f) || !Near(right, kShiftAlongsideOffset))
			failures++;
		// Level or in front (ahead >= kShiftInFront): aim straight at the
		// suspect, to cut across its nose.
		ShiftCaseAimOffset(6.0f, kShiftInFront, ahead, right);
		if(!Near(ahead, 0.0f) || !Near(right, 0.0f))
			failures++;
		ShiftCaseAimOffset(6.0f, 3.0f, ahead, right);
		if(!Near(ahead, 0.0f) || !Near(right, 0.0f))
			failures++;
		// Just behind the threshold: still offset, still pulling alongside.
		ShiftCaseAimOffset(6.0f, kShiftInFront - 0.1f, ahead, right);
		if(!Near(ahead, 0.0f) || !Near(right, kShiftAlongsideOffset))
			failures++;
	}

	// --- the aim point in the suspect's frame ------------------------------
	// The caller turns (ahead, right) into world coordinates with
	// Right = (forward.y, -forward.x).  For a suspect heading north
	// (forward (0,1)) the alongside point is 4 m to the east; for a
	// suspect heading east (forward (1,0)) it is 4 m to the south.
	{
		const float fx = 0.0f, fy = 1.0f;
		const float sx = 100.0f, sy = 200.0f;
		float ahead, right;
		ShiftCaseAimOffset(20.0f, -5.0f, ahead, right);
		const float tx = sx + fx*ahead + fy*right;
		const float ty = sy + fy*ahead - fx*right;
		if(!Near(tx, 104.0f) || !Near(ty, 200.0f))
			failures++;
	}
	{
		const float fx = 1.0f, fy = 0.0f;
		const float sx = 100.0f, sy = 200.0f;
		float ahead, right;
		ShiftCaseAimOffset(20.0f, -5.0f, ahead, right);
		const float tx = sx + fx*ahead + fy*right;
		const float ty = sy + fy*ahead - fx*right;
		if(!Near(tx, 100.0f) || !Near(ty, 196.0f))
			failures++;
	}

	if(failures == 0)
		std::printf("shift chase tests: all passed\n");
	else
		std::printf("shift chase tests: %d failure(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
