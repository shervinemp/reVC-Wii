// Host-side test for the smuggling run's formation helpers (REVC-47).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -I src/core tests/wii_run_target_test.cpp -o run_target_test
//   ./run_target_test
//
// The scripted smuggling run exposed two things the bots have to get right:
//   * loaded boats must hold at their crate while the rest of the crew is
//     still fetching theirs, or the run's 50 m party leash drags boats back
//     across each other;
//   * each boat needs its own unload point inside the 35 m ring, and the
//     speed cap has to drop below the 3 m/s the unload allows before it
//     reaches the ring.

#include "RunFormation.h"

#include <cmath>

static bool
Near(float a, float b, float eps = 1e-4f)
{
	return std::fabs(a - b) <= eps;
}

int
main()
{
	int failures = 0;

	// --- waiting for the crew ---------------------------------------------
	{
		const bool has[4] = { true, true, true, true };
		const bool loaded[4] = { false, false, false, false };
		const bool done[4] = { false, false, false, false };
		if(!RunHoldForCrew(has, loaded, done, 4))
			failures++;
	}
	{
		const bool has[4] = { true, true, true, true };
		const bool loaded[4] = { true, true, true, false };
		const bool done[4] = { false, false, false, false };
		if(!RunHoldForCrew(has, loaded, done, 4))
			failures++;
	}
	{
		const bool has[4] = { true, true, true, true };
		const bool loaded[4] = { true, true, true, true };
		const bool done[4] = { false, false, false, false };
		if(RunHoldForCrew(has, loaded, done, 4))
			failures++;
	}
	// A delivered player does not hold the crew: DeliverCrate clears loaded
	// and sets delivered.
	{
		const bool has[4] = { true, true, true, true };
		const bool loaded[4] = { false, true, true, true };
		const bool done[4] = { true, false, false, false };
		if(RunHoldForCrew(has, loaded, done, 4))
			failures++;
	}
	// No crates at all.
	{
		const bool has[4] = { false, false, false, false };
		const bool loaded[4] = { false, false, false, false };
		const bool done[4] = { false, false, false, false };
		if(RunHoldForCrew(has, loaded, done, 4))
			failures++;
	}

	// --- unload points ------------------------------------------------------
	// Four slots across the route at +-21 and +-7 (kCargoSpacing 14), drop
	// at (0,0), route heading north.
	{
		const float lateral[4] = { -21.0f, -7.0f, 7.0f, 21.0f };
		float xs[4], ys[4];
		for(int i = 0; i < 4; i++)
			RunUnloadPoint(0.0f, 0.0f, 0.0f, 1.0f, lateral[i], xs[i], ys[i]);
		for(int i = 0; i < 4; i++){
			// Inside the 35 m drop ring and on the near side of the drop.
			const float d = std::sqrt(xs[i]*xs[i] + ys[i]*ys[i]);
			if(d >= 35.0f)
				failures++;
			if(ys[i] >= 0.0f)
				failures++;
			if(!Near(ys[i], -6.0f))
				failures++;
			// Adjacent points stay apart (9.8 m here).
			if(i > 0){
				const float dx = xs[i] - xs[i - 1];
				const float dy = ys[i] - ys[i - 1];
				const float sep = std::sqrt(dx*dx + dy*dy);
				if(sep < 9.0f)
					failures++;
			}
		}
		if(!Near(xs[0], -14.7f) || !Near(xs[3], 14.7f))
			failures++;
	}
	// The same rule turned with the route: drop (100,200), dir (-1,0) (sail
	// west), lateral +7 puts the point north of the drop by 4.9 m.
	{
		float x, y;
		RunUnloadPoint(100.0f, 200.0f, -1.0f, 0.0f, 7.0f, x, y);
		if(!Near(x, 106.0f) || !Near(y, 204.9f))
			failures++;
	}
	// Two players: lateral +-7, still inside the ring.
	{
		float x, y;
		RunUnloadPoint(0.0f, 0.0f, 0.0f, 1.0f, -7.0f, x, y);
		if(!Near(x, -4.9f) || !Near(y, -6.0f))
			failures++;
	}

	// --- party wall ---------------------------------------------------------
	// The smuggling run stands the co-op party wall and the 50 m driving
	// leash aside while it is on, and puts them back when it ends.  Without
	// this the leash teleported boats that were working the crate line and
	// the drop ring back behind player 1 (REVC-47 final logs: 31 and 29
	// "brought back" lines per completed run).
	if(!RunStandsPartyWallAside(true))
		failures++;
	if(RunStandsPartyWallAside(false))
		failures++;

	// --- police boat spawn clearance ---------------------------------------
	// The Predator must not spawn on top of a crew boat: the water-node
	// search accepts a node up to 200 m from its 130 m aim point, and a
	// seed-1 boot put it at -604,-1280 on player 1's boat and crashed.
	{
		const float crewX[4] = { -604.0f, -590.0f, -618.0f, -604.0f };
		const float crewY[4] = { -1280.0f, -1288.0f, -1288.0f, -1296.0f };
		// The exact same spot is rejected.
		if(RunSpawnClearOfCrew(-604.0f, -1280.0f, crewX, crewY, 4, 80.0f))
			failures++;
		// One metre inside 80 m is rejected.
		if(RunSpawnClearOfCrew(-604.0f, -1280.0f + 79.9f, crewX, crewY, 4, 80.0f))
			failures++;
		// Exactly 80 m from the nearest boat is accepted (the test is '<').
		if(!RunSpawnClearOfCrew(-604.0f, -1280.0f + 80.0f, crewX, crewY, 4, 80.0f))
			failures++;
		// Near the fourth boat, far from the first, is still rejected.
		if(RunSpawnClearOfCrew(-604.0f, -1296.0f + 10.0f, crewX, crewY, 4, 80.0f))
			failures++;
		// The 130 m aim point is accepted.
		if(!RunSpawnClearOfCrew(-604.0f, -1280.0f + 130.0f, crewX, crewY, 4, 80.0f))
			failures++;
		// No crew boats: nothing to collide with.
		if(!RunSpawnClearOfCrew(0.0f, 0.0f, crewX, crewY, 0, 80.0f))
			failures++;
	}

	// --- speed cap ----------------------------------------------------------
	// Fetching a crate: full throttle until 30 m, then 0.05 (2.5 m/s).
	if(!Near(RunSeekSpeedCap(false, 100.0f), 1.0f))
		failures++;
	if(!Near(RunSeekSpeedCap(false, 30.0f), 1.0f))
		failures++;
	if(!Near(RunSeekSpeedCap(false, 29.9f), 0.05f))
		failures++;
	if(!Near(RunSeekSpeedCap(false, 5.0f), 0.05f))
		failures++;
	// Unloading: 0.12 (6 m/s) until 18 m from the unload point, then 0.03
	// (1.5 m/s) -- half of the 3 m/s (0.06) kDropSpeed allows.
	if(!Near(RunSeekSpeedCap(true, 100.0f), 0.12f))
		failures++;
	if(!Near(RunSeekSpeedCap(true, 20.0f), 0.12f))
		failures++;
	if(!Near(RunSeekSpeedCap(true, 18.0f), 0.03f))
		failures++;
	if(!Near(RunSeekSpeedCap(true, 5.0f), 0.03f))
		failures++;
	if(RunSeekSpeedCap(true, 5.0f) >= 0.06f)
		failures++;

	return failures == 0 ? 0 : 1;
}
