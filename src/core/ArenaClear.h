#ifndef __GTA_ARENACLEAR_H__
#define __GTA_ARENACLEAR_H__

// Arena clearing for the minigames (REVC-51).
//
// A mode played in the middle of the city had the city in it: ordinary traffic
// and pedestrians stood inside the ring and drove through it.  When a mode
// starts, the ordinary vehicles and peds inside its ring are taken out of the
// world with the engine's own destructors (so the vehicle and population
// counters go down with them and the population manager puts new ones back
// outside the ring, and after the mode ends).
//
// Anything the mode or the party owns is never touched:
//   * a mode's own vehicles (the derby's loaners, the RC toys, the pitch ball,
//     the shift's cruiser and suspect car, the run's boats and Predators) are
//     MISSION_VEHICLE and named by CCoopModes::IsModeVehicle;
//   * a vehicle a player is in, using, or getting into stays;
//   * a MISSION_CHAR / UNK_CHAR ped or occupant (players, the shift's suspect,
//     the run's police boat crew) stays;
//   * a ped riding in a vehicle that stayed stays with it.
//
// Kept as plain functions in their own header so tests/wii_arena_clear_test.cpp
// checks the same rules the game uses.

// The mode numbers match CCoopModes::eMenuMode (CoopModes.h); CoopModes.cpp
// static-asserts that the two enumerations agree.
enum eArenaMode
{
	ARENA_MODE_SHIFT = 0,
	ARENA_MODE_RUN = 1,
	ARENA_MODE_DERBY = 2,
	ARENA_MODE_RC = 3,
	ARENA_MODE_DANCE = 4,
	ARENA_MODE_CNR = 5,
	ARENA_MODE_PITCH = 6,
	ARENA_MODE_KOTH = 7
};

// The ring each mode clears, in metres.  These are the arenas the modes are
// played in (kDerbyRadius, kRcRadius, kDanceFloor, kCnRArena, kPitchRingRadius,
// kKothRadius in CoopModes.cpp).  The cop shift and the smuggling run are
// whole-city jobs with no ring and clear nothing.
inline float
ArenaClearRadius(int mode)
{
	switch(mode){
	case ARENA_MODE_DERBY: return 14.0f;	// kDerbyRadius
	case ARENA_MODE_RC: return 16.0f;	// kRcRadius
	case ARENA_MODE_DANCE: return 8.0f;	// kDanceFloor
	case ARENA_MODE_CNR: return 34.0f;	// kCnRArena
	case ARENA_MODE_PITCH: return 19.5f;	// kPitchRingRadius
	case ARENA_MODE_KOTH: return 12.0f;	// kKothRadius
	default: return 0.0f;
	}
}

// Whether (x, y) is inside the ring, centre included and the edge itself
// inside it.  Height is ignored: the arena is a flat ring and a ped on the
// kerb above it is still in the ring.
inline bool
ArenaInRing(float x, float y, float centreX, float centreY, float radius)
{
	if(radius <= 0.0f)
		return false;
	const float dx = x - centreX;
	const float dy = y - centreY;
	return dx*dx + dy*dy <= radius*radius;
}

// Whether an ordinary vehicle inside the ring should be removed.
//   inRing            its origin is inside the ring
//   isModeVehicle     MISSION_VEHICLE / PERMANENT_VEHICLE, or IsModeVehicle
//   hasPlayer          a player drives, rides in, or is getting into it
//   hasMissionOccupant a MISSION_CHAR / UNK_CHAR driver or passenger
//   canBeDeleted       CVehicle::CanBeDeleted (nil for someone getting in,
//                       mission occupants, and non-random vehicle kinds)
inline bool
ArenaShouldRemoveVehicle(bool inRing, bool isModeVehicle, bool hasPlayer,
                          bool hasMissionOccupant, bool canBeDeleted)
{
	if(!inRing || !canBeDeleted)
		return false;
	if(isModeVehicle || hasPlayer || hasMissionOccupant)
		return false;
	return true;
}

// Whether an ordinary ped inside the ring should be removed.
//   inRing         the ped's origin is inside the ring
//   isPlayer       one of the party's peds
//   isMissionPed  CharCreatedBy is not RANDOM_CHAR (MISSION_CHAR / UNK_CHAR)
//   inKeptVehicle riding in a vehicle that stayed (players' car, a mode car)
//   canBeDeleted   CPed::CanBeDeleted
inline bool
ArenaShouldRemovePed(bool inRing, bool isPlayer, bool isMissionPed,
                      bool inKeptVehicle, bool canBeDeleted)
{
	if(!inRing || !canBeDeleted)
		return false;
	if(isPlayer || isMissionPed || inKeptVehicle)
		return false;
	return true;
}

#endif
