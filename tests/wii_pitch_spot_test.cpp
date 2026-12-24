// Host-side test for the Caddy football ball-spot candidate rules (REVC-44).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -I src/core tests/wii_pitch_spot_test.cpp -o pitch_spot_test
//   ./pitch_spot_test
//
// The airport pitch is played inside a 19.5 m ring (kPitchRingRadius), and
// a ball outside that ring is reset forever (REVC-40).  The candidate list
// has to stay inside it, and the stuck-cycle shift has to walk the whole list
// instead of landing on the same obstructed spot.

#include "PitchSpot.h"

#include <cmath>

int
main()
{
	int failures = 0;
	const float clearance = 4.0f;
	const float ringRadius = 19.5f;
	const float expected[7] = { 0.0f, 5.0f, -5.0f, 10.0f, -10.0f, 15.0f, -15.0f };

	// The seven offsets: centre, then five, ten and fifteen metres either
	// side, all inside the ring.
	for(int i = 0; i < kPitchSpotCount; i++){
		const float offset = PitchSpotOffset(i, clearance);
		if(std::fabs(offset - expected[i]) > 1e-5f)
			failures++;
		if(std::fabs(offset) >= ringRadius)
			failures++;
	}
	if(kPitchSpotCount != 7)
		failures++;

	// One stuck cycle: every shift must visit every candidate exactly once and
	// must start on the candidate the shift names (so a stuck ball moves off
	// the spot it was just stuck on).
	for(int shift = 0; shift < kPitchSpotCount; shift++){
		bool seen[7] = { false };
		for(int attempt = 0; attempt < kPitchSpotCount; attempt++){
			const int index = PitchSpotIndex(attempt, shift);
			if(index < 0 || index >= kPitchSpotCount || seen[index])
				failures++;
			else
				seen[index] = true;
		}
		if(PitchSpotIndex(0, shift) != shift)
			failures++;
	}
	// The REVC-40 wrap: the sequence never leaves the seven candidates.
	for(int shift = 0; shift < kPitchSpotCount; shift++){
		for(int attempt = 0; attempt < 2*kPitchSpotCount; attempt++){
			const int index = PitchSpotIndex(attempt, shift);
			if(index < 0 || index >= kPitchSpotCount)
				failures++;
		}
	}
	return failures == 0 ? 0 : 1;
}
