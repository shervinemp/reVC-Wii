#ifndef __GTA_RUNFORMATION_H__
#define __GTA_RUNFORMATION_H__

// Smuggling run formation and scripted-seek helpers (REVC-47).
//
// Kept as plain functions in their own header so the host test in
// tests/wii_run_target_test.cpp checks the same rules the mode uses.

// Whether the crew is still fetching its crates: true while anyone who
// still owes a delivery has not picked up theirs.  Boats that already have
// theirs hold at their crate until this is false, so the run's usual 50 m
// party leash is not tripped by four boats pulling different ways.
inline bool RunHoldForCrew(const bool *hasCrate, const bool *loaded,
                            const bool *delivered, int players)
{
	for(int i = 0; i < players; i++)
		if(hasCrate[i] && !delivered[i] && !loaded[i])
			return true;
	return false;
}

// Where inside the drop ring a boat unloads.  `dir` is the unit vector from
// the crew towards the drop, `lateral` the boat's own slot across the route
// in metres.  Six metres short of the drop centre and 0.7 of the slot to the
// side: all four slots (lateral -21, -7, 7, 21) are within 16 m of the ring
// centre (kDropRadius is 35 m) and 9.8 m apart, so the boats do not cross or
// pile up on the way in or while unloading.
inline void RunUnloadPoint(float dropX, float dropY, float dirX, float dirY,
                            float lateral, float &outX, float &outY)
{
	outX = dropX - dirX*6.0f + dirY*lateral*0.7f;
	outY = dropY - dirY*6.0f - dirX*lateral*0.7f;
}

// The scripted seek's speed cap for the smuggling run.
//  - Fetching a crate: full throttle until the last 30 m, then 0.05 (2.5 m/s).
//  - Unloading: 0.12 (6 m/s) -- a boat needs thrust to steer -- until 18 m
//    from its unload point, then 0.03 (1.5 m/s), half of the 3 m/s the
//    unload allows (kDropSpeed in CoopModes.cpp).
inline float RunSeekSpeedCap(bool unloading, float distance)
{
	if(!unloading)
		return distance < 30.0f ? 0.05f : 1.0f;
	if(distance > 18.0f)
		return 0.12f;
	return 0.03f;
}

#endif
