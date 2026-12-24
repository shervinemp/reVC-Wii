// Host-side test for the menu venue search heights (REVC-46).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -I src/core tests/wii_venue_search_test.cpp -o venue_search_test
//   ./venue_search_test
//
// Two defects this locks down:
//   * the base square was tested for clearance at the venue table's z rather
//     than the ground height found under it, so a base whose z was below the
//     terrain probed underground and was refused even when it was open;
//   * the ring search looked for ground up to 60 m above the base, which
//     found the stadium's canopy roof (z 31..33) over the plaza (z 7.7) and
//     put the party on the roof.

#include "VenueSearch.h"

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

	// The probe is 1.2 m above the ground the party stands on.
	if(!Near(VenueProbeZ(7.7f), 8.9f))
		failures++;
	if(!Near(VenueProbeZ(11.52f), 12.72f))
		failures++;
	if(!Near(VenueProbeZ(13.83f), 15.03f))
		failures++;

	// Ring search starts 5 m above the base's own ground, well below the
	// stadium canopy at 31..33 m.
	{
		const float query = VenueRingQueryZ(true, 7.7f, 10.0f);
		if(!Near(query, 12.7f))
			failures++;
		if(query >= 31.0f)
			failures++;
	}
	// The beach base: ground 11.52, stored z 11.5.
	if(!Near(VenueRingQueryZ(true, 11.52f, 11.5f), 16.52f))
		failures++;
	// A base that is not on land has no ground of its own; its stored z is
	// the reference (10 -> 15), still far below a roof.
	if(!Near(VenueRingQueryZ(false, 0.0f, 10.0f), 15.0f))
		failures++;
	// A base lower than its terrain is still queried from its real ground.
	if(!Near(VenueRingQueryZ(true, 9.75f, 0.0f), 14.75f))
		failures++;

	return failures == 0 ? 0 : 1;
}
