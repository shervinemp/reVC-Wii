// Host-side test for the minigame arena clearing rules (REVC-51).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_arena_clear_test.cpp -o arena_clear_test
//   ./arena_clear_test
//
// When a mode starts, ordinary traffic and pedestrians inside its ring are
// removed.  The mode's own vehicles (MISSION/PERMANENT, IsModeVehicle) and
// the party (player peds, their vehicles, mission peds) are never removed.
// These checks pin down each mode's ring radius, the ring boundary, and every
// protection flag.

#include "ArenaClear.h"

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

	// --- the ring each mode clears ----------------------------------------
	if(!Near(ArenaClearRadius(ARENA_MODE_SHIFT), 0.0f))
		failures++;
	if(!Near(ArenaClearRadius(ARENA_MODE_RUN), 0.0f))
		failures++;
	if(!Near(ArenaClearRadius(ARENA_MODE_DERBY), 14.0f))
		failures++;
	if(!Near(ArenaClearRadius(ARENA_MODE_RC), 16.0f))
		failures++;
	if(!Near(ArenaClearRadius(ARENA_MODE_DANCE), 8.0f))
		failures++;
	if(!Near(ArenaClearRadius(ARENA_MODE_CNR), 34.0f))
		failures++;
	if(!Near(ArenaClearRadius(ARENA_MODE_PITCH), 19.5f))
		failures++;
	if(!Near(ArenaClearRadius(ARENA_MODE_KOTH), 12.0f))
		failures++;
	// Unknown modes clear nothing rather than guessing a ring.
	if(!Near(ArenaClearRadius(-1), 0.0f))
		failures++;
	if(!Near(ArenaClearRadius(8), 0.0f))
		failures++;

	// --- inside the ring ---------------------------------------------------
	// The shift and run have radius 0: nothing is ever inside.
	if(ArenaInRing(540.0f, -1400.0f, 540.0f, -1400.0f, 0.0f))
		failures++;
	if(ArenaInRing(540.0f, -1400.0f, 540.0f, -1400.0f, -5.0f))
		failures++;
	// The centre, just inside, the edge itself (inside), just outside.
	if(!ArenaInRing(540.0f, -1400.0f, 540.0f, -1400.0f, 8.0f))
		failures++;
	if(!ArenaInRing(547.999f, -1400.0f, 540.0f, -1400.0f, 8.0f))
		failures++;
	if(!ArenaInRing(548.0f, -1400.0f, 540.0f, -1400.0f, 8.0f))
		failures++;
	if(ArenaInRing(548.001f, -1400.0f, 540.0f, -1400.0f, 8.0f))
		failures++;
	if(!ArenaInRing(532.0f, -1400.0f, 540.0f, -1400.0f, 8.0f))
		failures++;
	if(!ArenaInRing(540.0f, -1392.0f, 540.0f, -1400.0f, 8.0f))
		failures++;
	if(ArenaInRing(540.0f, -1391.999f, 540.0f, -1400.0f, 8.0f))
		failures++;
	// Diagonal boundary: (3,4) is exactly 5 m out.
	if(!ArenaInRing(3.0f, 4.0f, 0.0f, 0.0f, 5.0f))
		failures++;
	if(ArenaInRing(3.001f, 4.0f, 0.0f, 0.0f, 5.0f))
		failures++;
	// Negative coordinates and a large arena.
	if(!ArenaInRing(-1150.0f, -400.0f, -1150.0f, -400.0f, 12.0f))
		failures++;
	if(!ArenaInRing(-1183.0f, -400.0f, -1150.0f, -400.0f, 34.0f))
		failures++;
	if(ArenaInRing(-1184.5f, -400.0f, -1150.0f, -400.0f, 34.0f))
		failures++;

	// --- vehicles -----------------------------------------------------------
	// Ordinary traffic inside the ring is removed.
	if(!ArenaShouldRemoveVehicle(true, false, false, false, true))
		failures++;
	// Scalars are not touched.
	if(ArenaShouldRemoveVehicle(false, false, false, false, true))
		failures++;
	// The engine refused deletion (getting in/out, non-random kind).
	if(ArenaShouldRemoveVehicle(true, false, false, false, false))
		failures++;
	// The mode's own vehicles (mission/permanent/IsModeVehicle).
	if(ArenaShouldRemoveVehicle(true, true, false, false, true))
		failures++;
	// A player's vehicle: driving, riding, or getting into it.
	if(ArenaShouldRemoveVehicle(true, false, true, false, true))
		failures++;
	// A vehicle with a mission ped at the wheel or in a seat.
	if(ArenaShouldRemoveVehicle(true, false, false, true, true))
		failures++;
	// Every protected kind together.
	if(ArenaShouldRemoveVehicle(true, true, true, true, true))
		failures++;
	// Protected outside the ring is still not removed.
	if(ArenaShouldRemoveVehicle(false, true, true, true, false))
		failures++;

	// --- pedestrians --------------------------------------------------------
	// Ordinary peds inside the ring are removed.
	if(!ArenaShouldRemovePed(true, false, false, false, true))
		failures++;
	// Outside the ring.
	if(ArenaShouldRemovePed(false, false, false, false, true))
		failures++;
	// Not deletable (in a vehicle, special state).
	if(ArenaShouldRemovePed(true, false, false, false, false))
		failures++;
	// A player ped is never removed.
	if(ArenaShouldRemovePed(true, true, false, false, true))
		failures++;
	// A mission/script ped is never removed.
	if(ArenaShouldRemovePed(true, false, true, false, true))
		failures++;
	// A ped riding in a vehicle that stayed stays.
	if(ArenaShouldRemovePed(true, false, false, true, true))
		failures++;
	// Every protected kind together.
	if(ArenaShouldRemovePed(true, true, true, true, true))
		failures++;

	// --- a whole dance floor at OCEAN BEACH (540, -1400), r = 8 -----------
	{
		const float cx = 540.0f, cy = -1400.0f;
		const float r = ArenaClearRadius(ARENA_MODE_DANCE);
		struct TestVehicle { float x, y; bool mode, player, mission, canDelete; bool expected; };
		const TestVehicle vehicles[] = {
			// ordinary traffic inside -> removed
			{ 540.0f, -1400.0f, false, false, false, true, true },
			{ 544.0f, -1398.0f, false, false, false, true, true },
			// ordinary traffic on the edge -> removed (the edge is inside)
			{ 548.0f, -1400.0f, false, false, false, true, true },
			// ordinary traffic outside -> kept
			{ 548.5f, -1400.0f, false, false, false, true, false },
			// the mode's own car inside -> kept
			{ 541.0f, -1401.0f, true, false, false, true, false },
			// a player's car inside -> kept
			{ 542.0f, -1402.0f, false, true, false, true, false },
			// a car with a mission ped inside -> kept
			{ 543.0f, -1403.0f, false, false, true, true, false },
			// the engine vetoes deletion -> kept
			{ 544.0f, -1404.0f, false, false, false, false, false },
		};
		int removed = 0;
		for(unsigned i = 0; i < sizeof(vehicles)/sizeof(vehicles[0]); i++){
			const TestVehicle &v = vehicles[i];
			const bool inRing = ArenaInRing(v.x, v.y, cx, cy, r);
			const bool remove = ArenaShouldRemoveVehicle(inRing, v.mode, v.player,
			                                             v.mission, v.canDelete);
			if(remove != v.expected)
				failures++;
			if(remove)
				removed++;
		}
		if(removed != 3)
			failures++;

		struct TestPed { float x, y; bool player, mission, inKeptVehicle, canDelete; bool expected; };
		const TestPed peds[] = {
			// ordinary pedestrians inside -> removed
			{ 540.0f, -1400.0f, false, false, false, true, true },
			{ 543.0f, -1397.0f, false, false, false, true, true },
			// on the edge -> removed
			{ 540.0f, -1392.0f, false, false, false, true, true },
			// outside -> kept
			{ 540.0f, -1391.9f, false, false, false, true, false },
			// a player inside -> kept
			{ 540.5f, -1400.0f, true, false, false, true, false },
			// a mission ped inside -> kept
			{ 541.0f, -1400.0f, false, true, false, true, false },
			// a ped riding in a kept vehicle -> kept
			{ 542.0f, -1400.0f, false, false, true, true, false },
			// the engine vetoes deletion -> kept
			{ 544.0f, -1400.0f, false, false, false, false, false },
		};
		int pedsRemoved = 0;
		for(unsigned i = 0; i < sizeof(peds)/sizeof(peds[0]); i++){
			const TestPed &p = peds[i];
			const bool inRing = ArenaInRing(p.x, p.y, cx, cy, r);
			const bool remove = ArenaShouldRemovePed(inRing, p.player, p.mission,
			                                         p.inKeptVehicle, p.canDelete);
			if(remove != p.expected)
				failures++;
			if(remove)
				pedsRemoved++;
		}
		if(pedsRemoved != 3)
			failures++;
	}

	if(failures == 0)
		std::printf("arena clear tests: all passed\n");
	else
		std::printf("arena clear tests: %d failure(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
