#ifndef __GTA_VENUESEARCH_H__
#define __GTA_VENUESEARCH_H__

// Menu venue search heights (REVC-46).
//
// Kept as plain functions in their own header so the host test in
// tests/wii_venue_search_test.cpp checks the same rules the mode uses.

// Clearance is tested at waist height above the square's ground: the
// 12-spoke AreaOpen probe is a horizontal line at this z, so a base whose z
// was below the terrain used to put the probe underground and refuse an open
// square.
inline float VenueProbeZ(float groundZ)
{
	return groundZ + 1.2f;
}

// The top of the vertical ground query for a ring candidate.  It starts five
// metres above the base's own ground (or the stored z when the base is not
// on land).  It used to start 60 m above the stored z, which found the
// stadium's canopy roof 25 m over the plaza and put the party on the roof.
inline float VenueRingQueryZ(bool baseOnLand, float baseGroundZ, float storedZ)
{
	return (baseOnLand ? baseGroundZ : storedZ) + 5.0f;
}

#endif
