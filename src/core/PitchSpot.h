#ifndef __GTA_PITCHSPOT_H__
#define __GTA_PITCHSPOT_H__

// Caddy football ball-spot candidates (REVC-44).
//
// Seven spots: the pitch centre, then five, ten and fifteen metres either
// side along the pitch's right axis (right = (forward.y, -forward.x)).  The
// last is still inside the 19.5 m pitch ring; a twentieth metre would spawn
// the ball outside the out-of-play line and reset it forever (REVC-40).
//
// Kept as plain functions in their own header so the host test in
// tests/wii_pitch_spot_test.cpp checks the same rules the mode uses.
const int kPitchSpotCount = 7;

// The candidate index to try on `attempt` when a stuck-cycle `shift` is in
// effect.  The sequence wraps around the seven candidates.
inline int PitchSpotIndex(int attempt, int shift)
{
	int index = (attempt + shift) % kPitchSpotCount;
	if(index < 0)
		index += kPitchSpotCount;
	return index;
}

// Signed offset from the pitch centre along the pitch's right axis, in metres.
// Index 0 is the centre; 1, 3, 5 are to the right at 5, 10, 15 m and 2, 4, 6
// are to the left at the same distances (one clearance plus a metre per step).
inline float PitchSpotOffset(int index, float clearance)
{
	if(index == 0)
		return 0.0f;
	const int step = (index + 1)/2;
	return (index & 1 ? 1.0f : -1.0f)*(float)step*(clearance + 1.0f);
}

#endif
